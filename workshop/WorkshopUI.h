#pragma once
#include "../Panel.h"
#include "Editor.h"
#include <StageKit/Renderer.h>

namespace Bellworks::Workshop {
// Generate actual turntable views of every loaded part, including user meshes.
// Keep one thumbnail per type. The main 3D view never has to draw the shelf.
inline NSArray<NSImage *> *makeThumbnails(const Editor &editor) {
    Renderer renderer;
    constexpr int w = 288, h = 162;
    renderer.init(MTLCreateSystemDefaultDevice(), w, {});
    auto target = renderer.captureTarget();
    auto images = [NSMutableArray array];
    for (int i = 0; i < int(editor.layout.lib.size()); ++i) {
        @autoreleasepool {
            reset();
            editor.gallery.sample(editor.layout.lib, i);
            renderer.render(target);
            renderer.wait();
            auto rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                               pixelsWide:w
                                                               pixelsHigh:h
                                                            bitsPerSample:8
                                                          samplesPerPixel:4
                                                                 hasAlpha:YES
                                                                 isPlanar:NO
                                                           colorSpaceName:NSDeviceRGBColorSpace
                                                              bytesPerRow:w * 4
                                                             bitsPerPixel:32];
            uint8_t *pixels = rep.bitmapData;
            [target getBytes:pixels
                 bytesPerRow:w * 4
                  fromRegion:MTLRegionMake2D(0, 0, w, h)
                 mipmapLevel:0];
            for (int j = 0; j < w * h; ++j) std::swap(pixels[4 * j], pixels[4 * j + 2]);
            NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(w, h)];
            [image addRepresentation:rep];
            [images addObject:image];
        }
    }
    reset();
    return images;
}

struct WorkshopUI : Editor {
    NSArray<NSImage *> *thumbs = nil;
    void draw() override {
        if (mode == Mode::Classic) {
            camera(orbit.eye(), orbit.aim, 26);
            Model::machine(course, run);
            return;
        }
        View v = view();
        camera(v.eye, v.aim, 26);
        Display::lighting();
        bool edit = mode == Mode::Build;
        Display::bench(layout.plan, edit);
        for (int i = 0; i < layout.count(); ++i) {
            if (place.moved && place.source == i) continue;
            int highlight = edit && (i == layout.selected || (i == hoverPiece && !place.active));
            const auto &p = layout.plan.pieces[i];
            gallery.part(layout.lib, p, highlight, play.motion[i]);
            if (edit && !finish(layout.lib[p.type])) {
                int next = nextPiece(layout.plan, layout.lib, i);
                if (next < 0 || (place.moved && next == place.source)) {
                    const Type &t = layout.lib[p.type];
                    push();
                    move(p.exit(t));
                    ry(-p.heading(t) * PI / 2);
                    Model::hoop({}, .34, .041, Display::mint);
                    cone({-.13}, {.18}, .131, 0, Display::mint);
                    pop();
                }
            }
        }
        if (place.moved) {
            bool valid = issue(place.piece, layout.plan, layout.lib, place.source).empty();
            gallery.part(layout.lib, place.piece, valid ? 1 : -1);
            V p = place.piece.p;
            V floor(p.x, table + .03f, p.z);
            auto color = valid ? Display::mint : Display::invalid;
            rod(p, floor, .015, color);
            Model::hoop(floor, .34, .03, color);
        }
        if (layout.start() >= 0 && !(place.moved && place.source == layout.start())) Model::marble(run);
    }

    static void lineText(NSString *s, float x, float y, float width, float size, unsigned col) {
        NSMutableParagraphStyle *style = [NSMutableParagraphStyle new];
        style.alignment = NSTextAlignmentCenter;
        style.lineBreakMode = NSLineBreakByTruncatingTail;
        NSDictionary *attrs = @{
            NSParagraphStyleAttributeName : style,
            NSFontAttributeName : [NSFont systemFontOfSize:size weight:NSFontWeightSemibold],
            NSForegroundColorAttributeName : Panel::color(col)
        };
        [s drawInRect:NSMakeRect(x, y, width, size * 1.55) withAttributes:attrs];
    }

    void paintUI(CGContextRef ctx) override {
        using namespace Panel;
        if (mode != Mode::Build) Panel::paint(ctx, *this);
        if (hide) return;
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx
                                                                                   flipped:YES];
        auto strong = NSFontWeightSemibold;
        constexpr unsigned turquoise = 0x70e6cc;
        bool edit = mode == Mode::Build;
        if (edit) {
            shade(ctx, 0, 138);
            shade(ctx, 900, 766);
            mark(ctx, 52, 49, .95);
            text(@"Bellworks", 86, 50, 29, white, NSFontWeightBold, 0);
            text(@"Studio", 238, 51, 24, amber, NSFontWeightMedium, 0);

            capsule(CGRectMake(20, 97, 326, 780), 22, color(0x101928, .962), color(white, .15));
            text(@"Parts", 39, 126, 25, white, strong, 0);
            if (tab != 3 || shelf().size() <= 8)
                text([NSString stringWithFormat:@"%d placed", layout.count()], 327, 126, 17, pale,
                     NSFontWeightMedium, 1);
            capsule(CGRectMake(34, 157, 300, 39), 12, color(0x070e18, .82));
            if (tab != 3)
                text(@"Click to connect  ·  Drag to place", 183, 696, 17, pale, NSFontWeightMedium);
            else if (shelf().size() <= 2) {
                symbol(@"cube.transparent", 183, 416, 36, turquoise);
                text(@"Add a mesh", 183, 459, 22, white, strong);
                text(@"Put an OBJ and part.json", 183, 492, 17, pale, NSFontWeightMedium);
                text(@"in a new part folder,", 183, 516, 17, pale, NSFontWeightMedium);
                text(@"then reload the library.", 183, 540, 17, pale, NSFontWeightMedium);
            }
            capsule(CGRectMake(36, 729, 294, 1), 0, color(white, .13));
            text(@"Base size", 39, 756, 22, white, strong, 0);
            text(@"Width", 106, 789, 16, pale, NSFontWeightMedium);
            text(@"Depth", 260, 789, 16, pale, NSFontWeightMedium);
            text(@(layout.plan.width).stringValue, 106, 829, 22, white, strong);
            text(@(layout.plan.depth).stringValue, 260, 829, 22, white, strong);

            if (layout.selected >= 0 || place.active) {
                const auto &p = place.active ? place.piece : layout.plan.pieces[layout.selected];
                const Type &t = layout.lib[p.type];
                capsule(CGRectMake(601, 793, 765, 73), 21, color(0x101928, .96), color(white, .18));
                lineText(@(t.name.c_str()), 611, 808, 183, 19, white);
                lineText([NSString stringWithFormat:@"X %g   Z %g   %d°", p.p.x, p.p.z, p.dir * 90], 611,
                         835, 183, 15, pale);
                text(@"Height", 1025, 816, 14, pale, NSFontWeightMedium);
                text([NSString stringWithFormat:@"%g", p.p.y], 1025, 839, 19, white, strong);
            } else {
                NSString *tip =
                    layout.count() == 0 ? @"Start with a gate, then click parts to extend the track."
                    : layout.outlet() >= 0
                        ? @"Click a part to extend the green outlet, or drag it anywhere."
                        : @"Select a piece to edit  ·  Drag empty space to orbit  ·  Scroll to zoom";
                text(tip, 960, 832, 19, white, NSFontWeightMedium);
            }
        }
        NSString *hint = nil;
        float hintX = 800, hintY = 110;
        for (auto b : targets()) {
            float x = b.x + b.w / 2, y = b.y + b.h / 2;
            bool hot = b.hit(mouseX, mouseY);
            CGRect frame = CGRectMake(b.x, b.y, b.w, b.h);
            NSString *icon = nil, *title = nil, *help = nil;
            bool primary = false, selected = false, disabled = false;
            switch (b.tool) {
            case Tool::Tab: {
                bool on = b.value == tab;
                NSString *labels[] = {@"Rails", @"Turns", @"Action", @"OBJ"};
                if (on || hot) capsule(frame, 11, color(on ? 0x294951 : 0x233345));
                text(labels[b.value], x, y, 17, on ? turquoise : white, strong);
                continue;
            }
            case Tool::Tile: {
                const auto &t = layout.lib[b.value];
                bool picked = place.active && place.piece.type == b.value;
                capsule(frame, 13, color(0x192639),
                        color(hot || picked ? turquoise : white, hot || picked ? .98 : .11));
                if (b.value < int(thumbs.count)) {
                    [NSGraphicsContext saveGraphicsState];
                    [[NSBezierPath bezierPathWithRoundedRect:CGRectInset(frame, 2, 2)
                                                     xRadius:12
                                                     yRadius:12] addClip];
                    [thumbs[b.value] drawInRect:NSMakeRect(b.x + 2, b.y + 2, b.w - 4, 77)
                                       fromRect:NSZeroRect
                                      operation:NSCompositingOperationSourceOver
                                       fraction:1
                                 respectFlipped:YES
                                          hints:nil];
                    [NSGraphicsContext restoreGraphicsState];
                }
                lineText(@(t.name.c_str()), b.x + 3, b.y + 81, b.w - 6, 16, hot ? turquoise : white);
                if (hot && !place.active) {
                    V end = t.path.back();
                    hint = t.kind == Kind::Start  ? @"Drop gate · one per table"
                           : t.kind == Kind::Loop ? @"Loop · add a booster before it"
                           : finish(t)
                               ? @"Finish · ends the run"
                               : [NSString stringWithFormat:@"%@   ·   ΔX %g   ΔY %g   ΔZ %g",
                                                            @(t.name.c_str()), end.x, end.y, end.z];
                    hintX = 564;
                    hintY = y;
                }
                continue;
            }
            case Tool::New:
                icon = @"plus";
                title = @"New";
                help = @"Blank table · Undo restores your layout";
                break;
            case Tool::Open:
                icon = @"folder";
                title = @"Open";
                break;
            case Tool::Save:
                icon = @"square.and.arrow.down";
                title = @"Save";
                break;
            case Tool::Undo:
                icon = @"arrow.uturn.backward";
                help = @"Undo · Z";
                disabled = layout.past.empty();
                break;
            case Tool::Redo:
                icon = @"arrow.uturn.forward";
                help = @"Redo · Y";
                disabled = layout.future.empty();
                break;
            case Tool::Example:
                icon = @"square.stack.3d.up";
                title = @"Example";
                help = @"Load the editable sample";
                break;
            case Tool::Classic:
                title = @"Classic";
                help = @"Play the original machine";
                break;
            case Tool::Top:
                icon = @"square.grid.3x3";
                selected = overhead;
                help = @"Top view · T";
                break;
            case Tool::View:
                icon = @"house";
                help = @"Frame the table · C";
                break;
            case Tool::Help:
                icon = @"questionmark";
                help = @"Building tips";
                break;
            case Tool::Test:
                icon = @"play.fill";
                title = @"Test run";
                primary = true;
                help = @"Drop marble · Space";
                break;
            case Tool::Edit:
                icon = @"hammer.fill";
                title = @"Workshop";
                help = @"Back to building · B";
                break;
            case Tool::Width:
            case Tool::Depth:
            case Tool::Height:
                icon = b.value < 0 ? @"minus" : @"plus";
                if (b.tool == Tool::Height) help = @"Adjust height of connected pieces · [ ]";
                break;
            case Tool::Rotate:
                icon = @"rotate.right";
                title = @"Rotate";
                help = @"Rotate · Q / E";
                break;
            case Tool::Swap:
                title = @"Swap";
                help = @"Replace and reconnect later pieces";
                break;
            case Tool::Duplicate:
                icon = @"plus.square.on.square";
                help = @"Place a duplicate";
                break;
            case Tool::Delete:
                icon = @"trash";
                help = @"Remove · Delete";
                break;
            case Tool::Cancel:
                title = @"Cancel";
                break;
            case Tool::Folder:
                icon = @"folder";
                title = @"Parts folder";
                break;
            case Tool::Reload:
                title = @"Reload";
                help = @"Reload parts";
                break;
            case Tool::Guide:
                icon = @"book";
                help = @"Open custom part guide";
                break;
            case Tool::Next:
            case Tool::Prev:
                icon = b.value > 0 ? @"chevron.right" : @"chevron.left";
                disabled = b.value > 0 ? (page + 1) * 8 >= int(shelf().size()) : page == 0;
                break;
            default:
                continue;
            }
            if (hot && help && !disabled) {
                hint = help;
                hintX = x;
                hintY = y < 100 ? 117 : y - 59;
            }
            unsigned fg = primary ? dark : disabled ? 0x738193 : selected ? turquoise : white;
            unsigned bg = primary            ? (hot ? 0xffd389 : amber)
                          : selected         ? 0x1a4848
                          : hot && !disabled ? 0x344359
                                             : 0x1b2739;
            capsule(frame, primary ? 26 : 14, color(bg, .98),
                    color(selected ? turquoise : white, hot ? .56 : .16));
            if (icon)
                symbol(icon, title ? b.x + (primary ? 56 : 24) : x, y,
                       primary ? 21
                       : title ? 17
                               : 20,
                       fg);
            if (title)
                text(title, x + (icon ? 13 : 0), y, primary ? 23 : b.h < 46 ? 16 : 18, fg, strong);
        }
        if (edit) {
            string error;
            if (place.moved) error = issue(place.piece, layout.plan, layout.lib, place.source);
            if (!error.empty() || messageTime > 0 || place.active || swapping) {
                hint = !error.empty()    ? @(error.c_str())
                       : messageTime > 0 ? @(message.c_str())
                       : swapping      ? @"Pick a replacement · following pieces reconnect automatically"
                       : place.snapped ? @"Connected · release to place"
                                       : @"Move to place · R rotates · [ ] height · Esc cancels";
                hintX = 960;
                hintY = 124;
            }
        }
        if (hint &&
            (messageTime > 0 || place.active || swapping || (hoverTime > .38f && hoverTime < 3))) {
            float width = min(775., [hint sizeWithAttributes:@{
                                        NSFontAttributeName : [NSFont systemFontOfSize:17 weight:strong]
                                    }]
                                            .width +
                                        34);
            float x = clamp(hintX - width / 2, 18.f, 1582.f - width);
            capsule(CGRectMake(x, hintY - 20, width, 40), 13, color(0x091320, .98), color(white, .2));
            lineText(hint, x + 10, hintY - 11, width - 20, 17, white);
        }
        [NSGraphicsContext restoreGraphicsState];
    }
};
} // namespace Bellworks::Workshop
