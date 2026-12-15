#include "Wizard.h"
#include "Import.h"
#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <cctype>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>

namespace Bellworks::Workshop::Wizard {
namespace fs = std::filesystem;
using Failure = std::runtime_error;

static void checkFile(const string &obj) {
    struct stat info{};
    if (lstat(obj.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size <= 0 ||
        info.st_size > 4 * 1024 * 1024)
        throw Failure("Choose a regular OBJ file up to 4 MiB");
}

// Propose a socket above the top surface at each end of the centreline.
// A vertical ray at the projected triangle gives the deck height. Sloped
// faces need extra vertical clearance for one perpendicular marble radius.
static V guess(const Model &model, float x) {
    const auto &mesh = model.mesh;
    V p(x, -1.e6f, (model.low.z + model.high.z) / 2);
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        auto pos = [&](int j) { return mesh.vertices[mesh.indices[i + j]].position; };
        V a = pos(0), b = pos(1), c = pos(2);
        V normal = norm(cross(b - a, c - a));
        if (fabsf(normal.y) < .4f) continue;
        auto inside = [&](V l, V r) { return cross(r - l, p - l).y * normal.y >= -.00001f; };
        if (inside(a, b) && inside(b, c) && inside(c, a)) {
            float dy = ((a.x - p.x) * normal.x + (a.z - p.z) * normal.z) / normal.y;
            p.y = max(p.y, a.y + dy + radius / fabsf(normal.y));
        }
    }
    if (p.y == -1.e6f) p.y = model.high.y + radius;
    return p;
}

Model inspect(const string &obj) {
    checkFile(obj);
    Model m;
    m.mesh = Meshes::loadOBJ(obj);
    if (m.mesh.indices.size() > 300000) throw Failure("OBJ exceeds 100,000 triangles");
    m.low = m.high = m.mesh.vertices.front().position;
    for (const auto &vertex : m.mesh.vertices) {
        V p = vertex.position;
        m.low = {min(m.low.x, p.x), min(m.low.y, p.y), min(m.low.z, p.z)};
        m.high = {max(m.high.x, p.x), max(m.high.y, p.y), max(m.high.z, p.z)};
    }
    V span = m.high - m.low;
    if (max({span.x, span.y, span.z}) > 64 || span.x < .001f)
        throw Failure("Export a track up to 64 units per axis with +X forward and +Y up");
    for (auto point : {m.low, m.high})
        if (max({fabsf(point.x), fabsf(point.y), fabsf(point.z)}) > 1056)
            throw Failure("Move the OBJ closer to the origin before export");
    std::ostringstream guide;
    guide.imbue(std::locale::classic());
    guide.precision(8);
    for (float x : {m.low.x, m.high.x}) {
        V p = guess(m, x);
        float grid = roundf(p.y * 2) / 2;
        if (fabsf(grid - p.y) < .00001f) p.y = grid == 0 ? 0 : grid;
        guide << x << ' ' << p.y << ' ' << p.z << '\n';
    }
    m.guide = guide.str();
    return m;
}

static V snap(V p) {
    return V(roundf(2 * p.x), roundf(2 * p.y), roundf(2 * p.z)) / 2;
}

vector<V> sockets(const string &text) {
    if (text.size() > 65536) throw Failure("Keep the guide within 64 KiB");
    std::istringstream file(text);
    vector<V> path;
    int line = 0;
    for (string row; std::getline(file, row);) {
        ++line;
        std::istringstream in(row);
        in.imbue(std::locale::classic());
        if ((in >> std::ws).eof()) continue;
        V p;
        string extra;
        if (!(in >> p.x >> p.y >> p.z) || in >> extra || !std::isfinite(dot(p, p)) ||
            max({fabsf(p.x), fabsf(p.y), fabsf(p.z)}) > 1024)
            throw Failure("Line " + std::to_string(line) + " needs X Y Z coordinates from −1024 to 1024");
        path.push_back(p);
    }
    if (path.size() < 2 || path.size() > 1024) throw Failure("Enter 2 to 1,024 guide points");
    path.back() = path.front() + snap(path.back() - path.front());
    if (len(path.back() - path.front()) == 0) throw Failure("Move the outlet away from the inlet");
    return path;
}

void install(const string &folder, const string &obj, const string &name, const string &text, int heading) {
    @autoreleasepool {
        checkFile(obj);
        auto points = sockets(text);
        V origin = points.front();
        auto coords = [](V p) { return @[ @(p.x), @(p.y), @(p.z) ]; };
        NSMutableArray *path = [NSMutableArray array];
        // Snap again after subtracting a fractional inlet. The manifest requires
        // exact half-unit values even when the initial point is off the grid.
        for (size_t i = 0; i < points.size(); ++i) {
            V local = points[i] - origin;
            [path addObject:coords(i + 1 == points.size() ? snap(local) : local)];
        }
        NSString *suffix = NSUUID.UUID.UUIDString.lowercaseString;
        NSDictionary *part = @{
            @"version": @1, @"id": [@"custom." stringByAppendingString:suffix],
            @"name": @(name.c_str()), @"mesh": @"model.obj", @"turn": @(heading),
            @"origin": coords(origin), @"path": path
        };
        NSData *json = [NSJSONSerialization dataWithJSONObject:part
                                                      options:NSJSONWritingPrettyPrinted error:nil];
        if (!json) throw Failure("Cannot encode guide");
        // Stage inside Parts on the same volume. The library ignores hidden
        // folders. Validate using the normal loader before publishing anything.
        fs::path root(folder);
        fs::path staging = root / (".draft-" + string(suffix.UTF8String));
        if (!fs::create_directory(staging)) throw Failure("Cannot create temporary part folder");
        struct Cleanup {
            fs::path temp;
            ~Cleanup() {
                std::error_code ignored;
                fs::remove_all(temp, ignored);
            }
        } cleanup{staging};
        auto draft = staging / "Draft";
        fs::create_directory(draft);
        fs::copy_file(obj, draft / "model.obj");
        if (![json writeToFile:@((draft / "part.json").c_str()) atomically:YES])
            throw Failure("Cannot save guide");
        vector<string> errors;
        Library test;
        loadParts(test, staging.string(), errors);
        if (!errors.empty()) throw Failure(errors.front());
        if (test.size() != 1) throw Failure("Cannot load the new part");
        string slug = name;
        for (auto &c : slug)
            if (!std::isalnum(static_cast<unsigned char>(c))) c = '-';
        auto target = root / (slug + "-" + string(suffix.UTF8String, 8));
        if (renamex_np(draft.c_str(), target.c_str(), RENAME_EXCL) != 0)
            throw Failure("Cannot install the new part. Check access to the Parts folder.");
    }
}
} // namespace Bellworks::Workshop::Wizard

using namespace Bellworks::Workshop;

@interface BellworksGuidePreview : NSView <NSTextViewDelegate> {
  @public
    Wizard::Model model;
    vector<V> points;
    NSTextField *status;
    NSButton *submit;
}
- (void)updateGuide:(NSString *)text;
@end

@implementation BellworksGuidePreview
- (void)textDidChange:(NSNotification *)notification {
    [self updateGuide:[notification.object string]];
}
- (void)updateGuide:(NSString *)text {
    try {
        points = Wizard::sockets(text.UTF8String);
        V exit = points.back() - points.front();
        status.stringValue = [NSString stringWithFormat:@"Snapped exit   %g   %g   %g   from the inlet",
                                                        exit.x, exit.y, exit.z];
        status.textColor = NSColor.secondaryLabelColor;
        submit.enabled = YES;
    } catch (const std::exception &e) {
        points.clear();
        status.stringValue = @(e.what());
        status.textColor = NSColor.systemRedColor;
        submit.enabled = NO;
    }
    self.needsDisplay = YES;
}
- (void)drawRect:(NSRect)dirty {
    const auto &mesh = model.mesh;
    for (bool top : {true, false}) {
        NSRect frame = NSMakeRect(top ? 0 : 268, 0, 258, 126);
        [[NSColor colorWithSRGBRed:.04 green:.10 blue:.16 alpha:1] setFill];
        [[NSBezierPath bezierPathWithRoundedRect:frame xRadius:8 yRadius:8] fill];
        auto height = [&](V p) { return top ? -p.z : p.y; };
        V center = (model.high + model.low) / 2, span = model.high - model.low;
        float w = span.x / 2, h = fabsf(height(span)) / 2;
        for (V p : points) {
            w = max(w, fabsf(p.x - center.x) + Bellworks::radius);
            h = max(h, fabsf(height(p - center)) + Bellworks::radius);
        }
        float scale = min(117.f / max(.01f, w), 52.f / max(.01f, h));
        auto at = [&](V p) {
            return NSMakePoint(NSMidX(frame) + scale * (p.x - center.x),
                               NSMidY(frame) + scale * height(p - center));
        };
        NSBezierPath *modelPath = [NSBezierPath bezierPath];
        size_t stride = 3 * (1 + mesh.indices.size() / 4800);
        for (size_t i = 0; i < mesh.indices.size(); i += stride) {
            auto p = [&](int j) { return at(mesh.vertices[mesh.indices[i + j]].position); };
            [modelPath moveToPoint:p(0)];
            [modelPath lineToPoint:p(1)];
            [modelPath lineToPoint:p(2)];
            [modelPath closePath];
        }
        [[NSColor colorWithWhite:.76 alpha:.5] setStroke];
        modelPath.lineWidth = .6;
        [modelPath stroke];
        if (points.empty()) continue;
        NSBezierPath *guide = [NSBezierPath bezierPath];
        [guide moveToPoint:at(points.front())];
        for (auto p : points) [guide lineToPoint:at(p)];
        guide.lineCapStyle = NSLineCapStyleRound;
        guide.lineJoinStyle = NSLineJoinStyleRound;
        guide.lineWidth = scale * 2 * Bellworks::radius;
        [[NSColor colorWithSRGBRed:.13 green:.97 blue:.83 alpha:.22] setStroke];
        [guide stroke];
        guide.lineWidth = 1.7;
        [[NSColor colorWithSRGBRed:.13 green:.97 blue:.83 alpha:1] setStroke];
        [guide stroke];
        for (bool end : {false, true}) {
            NSPoint p = at(end ? points.back() : points.front());
            [(end ? NSColor.systemOrangeColor : NSColor.systemGreenColor) setFill];
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x - 4, p.y - 4, 8, 8)] fill];
        }
    }
}
@end

namespace Bellworks::Workshop {
bool importPart(const string &partsFolder, string &error) {
    error.clear();
    NSOpenPanel *picker = [NSOpenPanel openPanel];
    picker.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"obj"] ];
    picker.prompt = @"Set sockets";
    picker.message = @"Choose an OBJ with +X forward at the entrance and +Y up.";
    if ([picker runModal] != NSModalResponseOK) return false;
    string file = picker.URL.fileSystemRepresentation;
    Wizard::Model model;
    try {
        model = Wizard::inspect(file);
    } catch (const std::exception &e) {
        error = e.what();
        return false;
    }

    NSAlert *dialog = [NSAlert new];
    dialog.messageText = @"Set the marble path";
    dialog.informativeText =
        @"Edit the suggested straight path in OBJ coordinates. Enter the marble centre at each "
         "socket and add points for curves. The shaded band shows the marble’s width.";
    NSView *form = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 526, 351)];
    auto label = [&](NSString *text, int x, int y, int width) {
        auto item = [NSTextField labelWithString:text];
        item.frame = NSMakeRect(x, y, width, 21);
        [form addSubview:item];
        return item;
    };
    label(@"Name", 0, 327, 57);
    auto name =
        [NSTextField textFieldWithString:picker.URL.lastPathComponent.stringByDeletingPathExtension];
    name.frame = NSMakeRect(58, 328, 217, 23);
    [form addSubview:name];
    label(@"Exit heading", 300, 327, 99);
    auto heading = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(389, 325, 137, 28) pullsDown:NO];
    [heading addItemsWithTitles:@[ @"+X   Straight", @"+Z   Right", @"−X   Back", @"−Z   Left" ]];
    [form addSubview:heading];

    label(@"Top view   ·   X and Z", 0, 296, 258);
    label(@"Side view   ·   X and Y", 268, 296, 258);
    auto preview = [[BellworksGuidePreview alloc] initWithFrame:NSMakeRect(0, 168, 526, 126)];
    preview->model = std::move(model);
    [form addSubview:preview];
    label(@"Guide points   ·   X Y Z", 0, 141, 255);
    label(@"Green inlet   /   Orange outlet", 268, 141, 258);
    label(@"Enter one point per line, starting", 268, 113, 258);
    label(@"in the +X direction. The last point", 268, 93, 258);
    label(@"snaps to the nearest half unit", 268, 73, 258);
    label(@"relative to the first.", 268, 53, 258);
    label(@"Allow 0.325 units above the deck.", 268, 29, 258);
    NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 30, 258, 107)];
    scroll.hasVerticalScroller = YES;
    scroll.borderType = NSBezelBorder;
    auto guide = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, scroll.contentSize.width, 107)];
    guide.richText = NO;
    guide.verticallyResizable = YES;
    guide.horizontallyResizable = NO;
    guide.minSize = NSMakeSize(0, scroll.contentSize.height);
    guide.maxSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
    guide.textContainer.containerSize = NSMakeSize(scroll.contentSize.width, CGFLOAT_MAX);
    guide.textContainer.widthTracksTextView = YES;
    guide.autoresizingMask = NSViewWidthSizable;
    guide.automaticDashSubstitutionEnabled = NO;
    guide.font = [NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
    guide.string = @(preview->model.guide.c_str());
    guide.delegate = preview;
    scroll.documentView = guide;
    [form addSubview:scroll];
    preview->status = label(@"", 0, 0, 526);
    dialog.accessoryView = form;
    preview->submit = [dialog addButtonWithTitle:@"Add to library"];
    [dialog addButtonWithTitle:@"Cancel"];
    [preview updateGuide:guide.string];
    while ([dialog runModal] == NSAlertFirstButtonReturn) {
        try {
            Wizard::install(partsFolder, file, name.stringValue.UTF8String,
                            guide.string.UTF8String, int(heading.indexOfSelectedItem));
            return true;
        } catch (const std::exception &e) {
            preview->status.stringValue = @(e.what());
            preview->status.toolTip = @(e.what());
            preview->status.textColor = NSColor.systemRedColor;
        }
    }
    return false;
}
} // namespace Bellworks::Workshop
