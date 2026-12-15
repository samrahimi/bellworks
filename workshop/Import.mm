#include "Import.h"
#include "Script.h"
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <cstring>
#include <stdexcept>
#include <sys/stat.h>

namespace Bellworks::Workshop {
namespace {
void require(bool valid, const string &reason) {
    if (!valid) throw std::runtime_error(reason);
}

string utf8(NSString *value) {
    return value.UTF8String ?: "";
}

NSString *text(NSDictionary *part, NSString *key) {
    NSString *s = part[key];
    require(
        [s isKindOfClass:NSString.class] &&
            [s stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length &&
            [s rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location == NSNotFound,
        utf8(key) + " must be a nonempty line of text");
    return s;
}

// Only a regular file inside the part directory is eligible. Do not follow links.
NSString *asset(NSString *folder, NSString *name, NSArray<NSString *> *extensions, off_t limit) {
    require([name isEqualToString:name.lastPathComponent] &&
                [extensions containsObject:name.pathExtension.lowercaseString],
            "Expected a local ." + utf8([extensions componentsJoinedByString:@" or ."]) + " filename");
    NSString *file = [folder stringByAppendingPathComponent:name];
    struct stat info{};
    require(lstat(file.fileSystemRepresentation, &info) == 0 && S_ISREG(info.st_mode),
            "Missing or non-regular file " + utf8(name));
    require(info.st_size > 0 && info.st_size <= limit, utf8(name) + " is empty or too large");
    return file;
}

double number(id value) {
    require([value isKindOfClass:NSNumber.class] &&
                CFGetTypeID((__bridge CFTypeRef)value) != CFBooleanGetTypeID() &&
                std::isfinite([value doubleValue]),
            "Expected a finite JSON number");
    return [value doubleValue];
}

void readPath(Type &t, NSDictionary *part) {
    double turn = number(part[@"turn"]);
    require(turn >= 0 && turn <= 3 && turn == floor(turn), "turn must be 0, 1, 2 or 3");
    t.turn = int(turn);
    NSArray *path = part[@"path"];
    require([path isKindOfClass:NSArray.class] && path.count >= 2 && path.count <= 1024,
            "path needs 2 to 1024 points");
    float length = 0;
    for (NSArray *point in path) {
        require([point isKindOfClass:NSArray.class] && point.count == 3, "Expected [x, y, z] in path");
        V p(number(point[0]), number(point[1]), number(point[2]));
        require(max({fabsf(p.x), fabsf(p.y), fabsf(p.z)}) <= 32,
                "path coordinates must be in [-32, 32]");
        if (t.path.empty()) {
            require(len(p) == 0, "path must start at [0, 0, 0]");
            t.path.push_back({});
            continue;
        }
        V prev = t.path.back();
        float d = len(p - prev);
        length += d;
        require(d >= .001f && length <= 96, "Separate points by at least 0.001 and keep length ≤ 96");
        // Densify sparse straight runs for picking and travel while preserving every corner.
        int n = int(ceilf(d * 8));
        for (int i = 1; i < n; ++i) t.path.push_back(mix(prev, p, float(i) / n));
        t.path.push_back(p);
    }
    V end = t.path.back();
    require(len(end) > 0, "The exit must differ from the entrance");
    for (float x : {end.x, end.y, end.z})
        require(x * 2 == roundf(x * 2), "Snap the last path point to the 0.5 grid on all three axes");
    auto aligned = [](V delta, int heading) {
        return dot(norm({delta.x, 0, delta.z}), rotate({1}, heading)) >= .9f;
    };
    require(aligned(t.path[1], 0), "Start the path in the +X direction");
    require(aligned(end - t.path[t.path.size() - 2], t.turn), "Last path segment must match turn");
}

// Preflight the image before the mesh is added to the library. StageKit's
// texture loader preserves its profile and performs the Metal upload on demand.
Meshes::Texture readTexture(NSString *file) {
    NSData *data = [NSData dataWithContentsOfFile:file];
    auto source = data ? CGImageSourceCreateWithData((__bridge CFDataRef)data, nullptr) : nullptr;
    require(source, "Cannot read " + utf8(file.lastPathComponent));
    NSString *type = (__bridge NSString *)CGImageSourceGetType(source);
    NSDictionary *meta = CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr));
    NSInteger w = [meta[(__bridge NSString *)kCGImagePropertyPixelWidth] integerValue];
    NSInteger h = [meta[(__bridge NSString *)kCGImagePropertyPixelHeight] integerValue];
    // ImageIO can report success on truncated files. Check the PNG IEND or
    // JPEG EOI marker, then request a full decode before checking status.
    static constexpr uint8_t pngEnd[] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 174, 66, 96, 130};
    static constexpr uint8_t jpgEnd[] = {0xff, 0xd9};
    auto endsWith = [&](const auto &end) {
        return data.length >= sizeof(end) &&
               memcmp((const uint8_t *)data.bytes + data.length - sizeof(end), end, sizeof(end)) == 0;
    };
    bool valid = (([type isEqual:@"public.png"] && endsWith(pngEnd)) ||
                  ([type isEqual:@"public.jpeg"] && endsWith(jpgEnd))) &&
                 w > 0 && h > 0 && w <= 2048 && h <= 2048;
    if (valid) {
        NSDictionary *decode = @{(__bridge NSString *)kCGImageSourceShouldCacheImmediately : @YES};
        auto image = CGImageSourceCreateImageAtIndex(source, 0, (__bridge CFDictionaryRef)decode);
        valid = image && CGImageSourceGetStatusAtIndex(source, 0) == kCGImageStatusComplete;
        if (image) CGImageRelease(image);
    }
    CFRelease(source);
    require(valid, "Use a valid PNG or JPEG no larger than 2048 × 2048");
    return Meshes::Texture(file.fileSystemRepresentation);
}

void validateIdentity(const Type &t, const Library &library) {
    require(t.id.size() >= 8 && t.id.size() <= 55 && t.id.compare(0, 7, "custom.") == 0 &&
                t.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_", 7) == string::npos,
            "Use custom. followed by 1–48 lowercase letters, digits, hyphens or underscores");
    require(findType(library, t.id) < 0, "Duplicate id " + t.id);
    NSString *name = @(t.name.c_str());
    require(name.length <= 24 &&
                [name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length &&
                [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location == NSNotFound,
            "Use a one-line name of at most 24 characters");
}

Meshes::Data readOBJ(Type &t, NSString *folder, const Library &library) {
    NSString *manifest = asset(folder, @"part.json", @[ @"json" ], 256 * 1024);
    NSData *data = [NSData dataWithContentsOfFile:manifest];
    require(data, "Cannot read part.json");
    NSDictionary *part = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    require([part isKindOfClass:NSDictionary.class], "Expected a JSON object in part.json");
    require(number(part[@"version"]) == 1, "Expected version 1");

    t.id = utf8(text(part, @"id"));
    t.name = utf8(text(part, @"name"));
    validateIdentity(t, library);
    readPath(t, part);

    auto file = asset(folder, text(part, @"mesh"), @[ @"obj" ], 4 * 1024 * 1024);
    auto obj = Meshes::loadOBJ(file.fileSystemRepresentation);
    require(obj.indices.size() <= 3 * 100000, "OBJ exceeds 100,000 triangles");
    // The importer keeps the original OBJ and records the inlet as its local origin.
    if (part[@"origin"]) {
        NSArray *values = part[@"origin"];
        require([values isKindOfClass:NSArray.class] && values.count == 3,
                "Expected [x, y, z] for origin");
        V origin(number(values[0]), number(values[1]), number(values[2]));
        require(max({fabsf(origin.x), fabsf(origin.y), fabsf(origin.z)}) <= 1024,
                "Origin coordinates must be in [-1024, 1024]");
        for (auto &vertex : obj.vertices) vertex.position -= origin;
    }
    if (part[@"texture"]) {
        auto image =
            asset(folder, text(part, @"texture"), @[ @"png", @"jpg", @"jpeg" ], 8 * 1024 * 1024);
        t.texture = readTexture(image);
    }
    return obj;
}

Type readPart(NSString *folder, const Library &library) {
    Type t{};
    t.kind = Kind::Custom;
    Meshes::Data mesh;
    struct stat info{};
    auto present = [&](NSString *name) {
        return lstat([folder stringByAppendingPathComponent:name].fileSystemRepresentation, &info) == 0;
    };
    if (present(@"part.bell")) {
        require(!present(@"part.json"), "Choose either part.bell or part.json in this folder");
        NSString *file = asset(folder, @"part.bell", @[ @"bell" ], 64 * 1024);
        NSString *source =
            [NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:nil];
        require(source && [source rangeOfString:@"\0"].location == NSNotFound,
                "Save part.bell as plain UTF-8 text");
        mesh = Script::Builder(t).build(utf8(source));
        validateIdentity(t, library);
    } else {
        require(present(@"part.json"), "Add part.bell or part.json to this folder");
        mesh = readOBJ(t, folder, library);
    }
    t.low = t.high = mesh.vertices.front().position;
    for (const auto &v : mesh.vertices) {
        V p = v.position;
        require(max({fabsf(p.x), fabsf(p.y), fabsf(p.z)}) <= 32,
                "Mesh coordinates must be in [-32, 32]");
        t.low = {min(t.low.x, p.x), min(t.low.y, p.y), min(t.low.z, p.z)};
        t.high = {max(t.high.x, p.x), max(t.high.y, p.y), max(t.high.z, p.z)};
    }
    t.mesh = std::make_shared<Meshes::Mesh>(std::move(mesh));
    return t;
}
} // namespace

void loadParts(Library &library, const string &directory, vector<string> &errors) {
    @autoreleasepool {
        NSFileManager *fm = NSFileManager.defaultManager;
        NSString *root = [fm stringWithFileSystemRepresentation:directory.c_str()
                                                         length:directory.size()];
        if (![fm fileExistsAtPath:root]) return;
        NSError *error = nil;
        NSArray *names = [fm contentsOfDirectoryAtPath:root error:&error];
        if (!names) {
            errors.push_back(utf8(error.localizedDescription));
            return;
        }
        int count = int(std::count_if(library.begin(), library.end(),
                                      [](const Type &t) { return t.kind == Kind::Custom; }));
        for (NSString *name in [names sortedArrayUsingSelector:@selector(compare:)]) {
            if ([name hasPrefix:@"."]) continue;
            NSString *folder = [root stringByAppendingPathComponent:name];
            struct stat info{};
            if (lstat(folder.fileSystemRepresentation, &info) != 0 || !S_ISDIR(info.st_mode)) continue;
            if (count == 32) {
                errors.push_back("Bellworks supports 32 custom types. Extra folders were skipped.");
                break;
            }
            @autoreleasepool {
                try {
                    library.push_back(readPart(folder, library));
                    ++count;
                } catch (const std::exception &e) {
                    string reason = e.what(), prefix = string(folder.fileSystemRepresentation) + "/";
                    if (reason.find(prefix) == 0) reason.erase(0, prefix.size());
                    errors.push_back(utf8(name) + ": " + reason);
                }
            }
        }
    }
}
} // namespace Bellworks::Workshop
