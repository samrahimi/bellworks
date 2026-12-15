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
    static constexpr unsigned colors[] = {0xff261b, 0x03e0cd, 0xffaa18, 0x886aff,
                                          0xff58aa, 0x75dd41, 0x358eff, 0xffead8};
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
            if (place.moved && (place.source == i || place.section.contains(i))) continue;
            int highlight = edit && (layout.contains(i) || (i == hoverPiece && !place.active));
            const auto &p = layout.plan.pieces[i];
            if (!findings.empty() && findings[finding].piece == i && !findings[finding].ok)
                highlight = -1;
            gallery.part(layout.lib, p, highlight, mechanism(i));
            if (edit && !finish(p.part(layout.lib))) {
                int next = nextPiece(layout.plan, layout.lib, i);
                if (next < 0 || (place.moved && next == place.source)) {
                    const Type &t = p.part(layout.lib);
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
            bool valid = placePart(false).empty();
            if (place.section.pieces.empty())
                gallery.part(layout.lib, place.piece, valid ? 1 : -1);
            else
                for (const auto &piece : place.section.moved(place.piece))
                    gallery.part(layout.lib, piece, valid ? 1 : -1);
            V p = place.piece.p;
            V floor(p.x, table + .03f, p.z);
            auto color = valid ? Display::mint : Display::invalid;
            rod(p, floor, .015, color);
            Model::hoop(floor, .34, .03, color);
        }
        if (!findings.empty() && !findings[finding].arc.empty()) {
            auto &f = findings[finding];
            const M &tint = f.ok ? Display::mint : Display::invalid;
            float distance = 0;
            for (size_t j = 1; j < f.arc.size(); ++j) {
                distance += len(f.arc[j] - f.arc[j - 1]);
                if (distance < .23f) continue;
                ball(f.arc[j], .067f, tint);
                distance = 0;
            }
            Model::hoop(f.arc.back(), .38f, .047f, tint);
            ball(f.arc.back(), .145f, tint);
        }
        if (edit) {
            if (layout.start() >= 0 && !(place.moved && (place.source == layout.start() ||
                                                         place.section.contains(layout.start()))))
                Model::marble(run);
        } else {
            for (int i = 0; i < released(); ++i) {
                const auto &r = marble(i).run;
                if (r.phase == Phase::Done && i + 1 < layout.plan.marbles) continue;
                if (r.phase == Phase::Chain && r.clock > .55f && i + 1 < layout.plan.marbles) continue;
                Model::marble(r.phase == Phase::Ready ? run : r, colors[i]);
            }
        }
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

    void telemetry(CGContextRef ctx) const {
        using namespace Panel;
        const auto &p = current();
        constexpr unsigned mint = 0x70e6cc;
        auto weight = NSFontWeightSemibold;
        capsule(CGRectMake(447, 715, 659, 76), 21, color(0x101928, .96), color(white, .18));
        Panel::dot(619, 737, 6, colors[tracked]);
        text([NSString stringWithFormat:@"Ball %d / %d", tracked + 1, layout.plan.marbles], 635, 737, 16,
             white, weight, 0, true);
        text([NSString stringWithFormat:@"%.2f u/s", p.speed()], 829, 737, 18, mint, weight, .5, true);
        NSString *timing = tickIndex < lastFrame()
                               ? [NSString stringWithFormat:@"%.2f / %.2f s", tickIndex / float(hz),
                                                            lastFrame() / float(hz)]
                               : [NSString stringWithFormat:@"Elapsed  %.2f s", tickIndex / float(hz)];
        text(timing, 1081, 737, 16, pale, weight, 1, true);
        // The strip keeps the entire recorded speed curve during a replay.
        capsule(CGRectMake(609, 756, 473, 23), 6, color(0x070e18));
        auto xFor = [&](int index) { return 609 + 473.f * index / max(1, int(speeds.size()) - 1); };
        float cursor = xFor(tickIndex - firstFrame());
        CGContextSaveGState(ctx);
        CGContextSetLineWidth(ctx, 1.6f);
        for (int pass = 0; pass < 2; ++pass) {
            CGContextSaveGState(ctx);
            CGContextClipToRect(ctx, pass ? CGRectMake(cursor, 750, 1084 - cursor, 35)
                                          : CGRectMake(608, 750, cursor - 608, 35));
            [color(pass ? 0x5c7288 : mint) setStroke];
            CGContextBeginPath(ctx);
            int n = int(speeds.size());
            for (int i = 0; i < min(n, 475); ++i) {
                int k = int(i * (n - 1.) / max(1, min(n, 475) - 1));
                float y = 777 - min(19.f, speeds[k] * 1.25f);
                if (!i)
                    CGContextMoveToPoint(ctx, xFor(k), y);
                else
                    CGContextAddLineToPoint(ctx, xFor(k), y);
            }
            CGContextStrokePath(ctx);
            CGContextRestoreGState(ctx);
        }
        CGContextRestoreGState(ctx);
        capsule(CGRectMake(cursor - 1.5f, 754, 3, 27), 1.5, color(amber));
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

            if (examples)
                capsule(CGRectMake(797, 90, 247, 117), 18, color(0x101928, .98), color(white, .18));
            if (setup) {
                capsule(CGRectMake(1166, 94, 404, 199), 20, color(0x101928, .98), color(white, .18));
                text(@"Timed releases", 1188, 122, 21, white, strong, 0);
                text(@"Marbles", 1188, 169, 18, pale, strong, 0);
                text(@"Interval", 1188, 221, 18, pale, strong, 0);
                const auto &p = layout.plan;
                float minimum = releaseMinimum(p, layout.lib);
                text(@(p.marbles).stringValue, 1446, 169, 20, white, strong);
                text([NSString stringWithFormat:@"%g s", max(minimum, p.interval)], 1446, 221, 20,
                     turquoise, strong);
                text(minimum > 1
                         ? [NSString stringWithFormat:@"Mechanism reset needs at least %g s", minimum]
                         : @"Choose up to 8 marbles, then click Test run",
                     1368, 266, 16, pale, NSFontWeightMedium);
            }
            if (!findings.empty()) {
                const auto &f = findings[finding];
                capsule(CGRectMake(595, 93, 716, 58), 17, color(0x101928, .98), color(white, .18));
                text([NSString stringWithFormat:@"%d/%zu", finding + 1, findings.size()], 634, 122, 16,
                     f.ok ? turquoise : amber, strong);
                lineText(@(f.message.c_str()), 673, 111, findings.size() > 1 ? 482 : 574, 17, white);
            }

            capsule(CGRectMake(20, 97, 326, 780), 22, color(0x101928, .962), color(white, .15));
            text(@"Parts", 39, 126, 25, white, strong, 0);
            if (tab != 3 || shelf().size() <= 8)
                text([NSString stringWithFormat:@"%d placed", layout.count()], 327, 126, 17, pale,
                     NSFontWeightMedium, 1);
            capsule(CGRectMake(34, 157, 300, 39), 12, color(0x070e18, .82));
            if (tab == 3 && shelf().size() <= 2) {
                symbol(@"cube.transparent", 183, 416, 36, turquoise);
                text(@"Add a part", 183, 459, 22, white, strong);
                text(@"Add an OBJ + JSON or a", 183, 492, 17, pale, NSFontWeightMedium);
                text(@"part.bell script to its folder,", 183, 516, 17, pale, NSFontWeightMedium);
                text(@"then reload the library.", 183, 540, 17, pale, NSFontWeightMedium);
            }
            capsule(CGRectMake(36, 729, 294, 1), 0, color(white, .13));
            text(@"Base", 39, 756, 22, white, strong, 0);
            text(@"Width", 106, 789, 16, pale, NSFontWeightMedium);
            text(@"Depth", 260, 789, 16, pale, NSFontWeightMedium);
            text(@(layout.plan.width).stringValue, 106, 829, 22, white, strong);
            text(@(layout.plan.depth).stringValue, 260, 829, 22, white, strong);

            if (layout.selected >= 0 || place.active) {
                const auto &p = place.active ? place.piece : layout.plan.pieces[layout.selected];
                const Type &t = p.part(layout.lib);
                auto panel = inspector();
                capsule(CGRectMake(panel.x, 793, panel.width, 73), 21, color(0x101928, .96),
                        color(white, .18));
                bool several = !place.active && layout.multiple();
                NSString *title = !several ? @(t.name.c_str())
                                           : [NSString stringWithFormat:selectedGroup() ? @"Group · %zu"
                                                                                        : @"%zu selected",
                                                                        layout.selection().size()];
                lineText(title, panel.x + 7, 807, 171, 19, white);
                lineText([NSString stringWithFormat:@"X %g   Z %g   %d°", p.p.x, p.p.z, p.dir * 90],
                         panel.x + 7, 834, 171, 15, pale);
                float x = panel.x + 330;
                auto value = [&](NSString *label, float number, unsigned col) {
                    text(label, x, 816, 15, pale, NSFontWeightMedium);
                    text([NSString stringWithFormat:@"%g", number], x, 839, 19, col, strong, .5, true);
                    x += 178;
                };
                value(@"Height", p.p.y, white);
                for (const auto &param : panel.params)
                    value(@(param.label.c_str()), param.value, turquoise);
            } else {
                NSString *tip =
                    layout.count() == 0 ? @"Start with a gate, then click parts to extend the track."
                    : layout.outlet() >= 0
                        ? @"Click a part to extend the green outlet, or drag it anywhere."
                        : @"Select a piece to edit  ·  Shift-click or Command-click to select more";
                text(tip, 960, 832, 19, white, NSFontWeightMedium);
            }
        }
        if (mode == Mode::Test && !speeds.empty()) telemetry(ctx);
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
                NSString *labels[] = {@"Rails", @"Turns", @"Action", @"Custom"};
                if (on || hot) capsule(frame, 11, color(on ? 0x294951 : 0x233345));
                text(labels[b.value], x, y, 16, on ? turquoise : white, strong);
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
                title = @"Examples";
                selected = examples;
                help = @"Open an editable example";
                break;
            case Tool::Starter:
                title = @"Clockwork lift";
                break;
            case Tool::JumpDemo:
                title = @"Six-unit jump";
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
                title = layout.plan.marbles == 1
                            ? @"Test run"
                            : [NSString stringWithFormat:@"Test × %d", layout.plan.marbles];
                primary = true;
                help = @"Drop marble · Space";
                break;
            case Tool::Checkpoint:
                title = @"Start here";
                help = @"Test from this inlet · P";
                break;
            case Tool::Check:
                title = findings.empty() ? @"Check track" : @"Close check";
                icon = @"point.topleft.down.curvedto.point.bottomright.up";
                selected = !findings.empty();
                help = @"Check connections and preview jumps · K";
                break;
            case Tool::Finding:
                icon = b.value == 0 ? @"xmark" : b.value < 0 ? @"chevron.left" : @"chevron.right";
                break;
            case Tool::Setup:
                icon = @"slider.horizontal.3";
                selected = setup || layout.plan.marbles > 1;
                help = @"Marbles and release interval";
                break;
            case Tool::Replay:
                title = @"Replay";
                icon = @"gobackward";
                help = @"Replay with timing and speed · P";
                break;
            case Tool::Seek:
                continue;
            case Tool::Count:
            case Tool::Interval: {
                const auto &p = layout.plan;
                float minimum = releaseMinimum(p, layout.lib);
                icon = b.value < 0 ? @"minus" : @"plus";
                if (b.tool == Tool::Count)
                    disabled = b.value < 0 ? p.marbles <= 1 : p.marbles >= 8;
                else
                    disabled = b.value < 0 ? p.interval <= minimum : p.interval >= 15;
                break;
            }
            case Tool::Edit:
                icon = @"hammer.fill";
                title = @"Workshop";
                help = @"Back to building · B";
                break;
            case Tool::Decal:
                title = layout.plan.decal ? @"Replace" : @"Add decal";
                icon = @"photo";
                help = @"Fit a PNG or JPEG to the base";
                break;
            case Tool::RemoveDecal:
                icon = @"xmark";
                help = @"Remove base image";
                break;
            case Tool::SetValue:
                if (hot) {
                    capsule(frame, 8, color(turquoise, .09));
                    hint = @"Click to type a value";
                    hintX = x;
                    hintY = y - 62;
                }
                continue;
            case Tool::Parameter: {
                const auto panel = inspector();
                const auto &p = panel.params[abs(b.value) - 1];
                icon = b.value < 0 ? @"minus" : @"plus";
                disabled = b.value < 0 ? p.value <= p.low : p.value >= p.high;
                help = p.key == "rise"       ? @"Slope · change the exit relative to the inlet"
                       : p.key == "strength" ? @"Minimum speed at the booster in units per second"
                       : p.key == "travel"   ? @"Vertical travel of the elevator"
                       : p.key == "radius"   ? @"Adjust the curve radius"
                                             : @"Change length and reconnect following pieces";
                break;
            }
            case Tool::Width:
            case Tool::Depth:
            case Tool::Height:
                icon = b.value < 0 ? @"minus" : @"plus";
                if (b.tool == Tool::Height)
                    help = layout.multiple() ? @"Raise or lower the selection · [ ]"
                                             : @"Adjust height of connected pieces · [ ]";
                break;
            case Tool::Rotate:
                icon = @"rotate.right";
                help = @"Rotate · Q / E";
                break;
            case Tool::Swap:
                title = @"Swap";
                help = @"Replace and reconnect later pieces";
                break;
            case Tool::Group:
                title = selectedGroup() ? @"Ungroup" : @"Group";
                selected = selectedGroup();
                disabled = !layout.multiple();
                help = disabled          ? @"Shift-click or Command-click to select more pieces"
                       : selectedGroup() ? @"Ungroup pieces · G"
                                         : @"Group selected pieces · G";
                break;
            case Tool::Duplicate:
                icon = @"plus.square.on.square";
                help = selectedGroup() ? @"Copy group · V to place another" : @"Place a duplicate";
                break;
            case Tool::Delete:
                icon = @"trash";
                help = selectedGroup() ? @"Delete group" : @"Remove · Delete";
                break;
            case Tool::Cancel:
                title = @"Cancel";
                break;
            case Tool::Import:
                title = @"Import OBJ";
                break;
            case Tool::Folder:
                icon = @"folder";
                help = @"Open parts folder";
                break;
            case Tool::Reload:
                icon = @"arrow.clockwise";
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
            if (hot && help && (!disabled || b.tool == Tool::Group)) {
                hint = help;
                hintX = x;
                hintY = y < 100 ? 117 : y - 59;
                if ((setup || examples) && y < 100) hint = nil;
            }
            unsigned fg = primary ? dark : disabled ? 0x738193 : selected ? turquoise : white;
            unsigned bg = primary            ? (hot ? 0xffd389 : amber)
                          : selected         ? 0x1a4848
                          : hot && !disabled ? 0x344359
                                             : 0x1b2739;
            capsule(frame, primary ? 26 : 14, color(bg, .98),
                    color(selected ? turquoise : white, hot ? .56 : .16));
            if (icon)
                symbol(icon, title ? b.x + (primary ? 30 : 24) : x, y,
                       primary ? 21
                       : title ? 17
                               : 20,
                       fg);
            if (title) text(title, x + (icon ? 13 : 0), y, primary ? 22 : b.h < 46 ? 16 : 18, fg, strong);
        }
        if (edit) {
            string error;
            if (place.moved) error = placePart(false);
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
