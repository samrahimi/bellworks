#pragma once
#import <Cocoa/Cocoa.h>
#include "Controls.h"

namespace Bellworks {
namespace Panel {
constexpr unsigned white = 0xfff9ea, amber = 0xffbc51, dark = 0x141a24, pale = 0xc3cbd6;
inline NSColor *color(unsigned c, CGFloat a = 1) {
    return [NSColor colorWithDeviceRed:(c >> 16) / 255. green:((c >> 8) & 255) / 255.
                                 blue:(c & 255) / 255. alpha:a];
}
inline void capsule(CGRect rect, float radius, NSColor *fill, NSColor *edge = nil) {
    auto path = [NSBezierPath bezierPathWithRoundedRect:rect xRadius:radius yRadius:radius];
    [fill setFill];
    [path fill];
    if (edge) {
        [edge setStroke];
        path.lineWidth = 1.2;
        [path stroke];
    }
}
inline void dot(float x, float y, float r, unsigned c) {
    [color(c) setFill];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r, y-r, 2*r, 2*r)] fill];
}

// Same continuous-loop mark on the window and the Dock tile.
inline void mark(CGContextRef ctx, float x, float y, float scale) {
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y);
    CGContextScaleCTM(ctx, scale, scale);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    CGContextSetLineWidth(ctx, 4.2);
    [color(amber) setStroke];
    CGContextMoveToPoint(ctx, -21, 13);
    CGContextAddCurveToPoint(ctx, -12, 13, 0, 15, 9, 6);
    CGContextAddCurveToPoint(ctx, 24, -9, 10, -23, -3, -11);
    CGContextAddCurveToPoint(ctx, -15, 0, -9, 15, 20, 15);
    CGContextStrokePath(ctx);
    dot(-14, 1, 5.5, 0xff5e3c);
    dot(-15.7, -.9, 1.25, white);
    CGContextRestoreGState(ctx);
}

inline float text(NSString *s, float x, float y, float size, unsigned c, CGFloat weight,
                  float alignment = .5f, bool digits = false) {
    auto f = digits ? [NSFont monospacedDigitSystemFontOfSize:size weight:weight]
                    : [NSFont systemFontOfSize:size weight:weight];
    NSDictionary *attr = @{NSFontAttributeName:f, NSForegroundColorAttributeName:color(c)};
    auto bounds = [s sizeWithAttributes:attr];
    [s drawAtPoint:CGPointMake(x - bounds.width * alignment, y - bounds.height * .5)
       withAttributes:attr];
    return bounds.width;
}
inline void symbol(NSString *name, float x, float y, float size, unsigned c) {
    // Cache pre-tinted symbols rather than resolving them on every frame.
    static NSMutableDictionary *cache = [NSMutableDictionary new];
    NSString *key = [NSString stringWithFormat:@"%@/%d/%u", name, int(size), c];
    NSImage *icon = cache[key];
    if (!icon) {
        NSImage *im = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
        auto config = [NSImageSymbolConfiguration configurationWithPointSize:size weight:NSFontWeightSemibold];
        im = [im imageWithSymbolConfiguration:config];
        icon = [NSImage imageWithSize:im.size flipped:NO drawingHandler:^BOOL(NSRect rect) {
            [im drawInRect:rect];
            [color(c) setFill];
            NSRectFillUsingOperation(rect, NSCompositingOperationSourceIn);
            return YES;
        }];
        cache[key] = icon;
    }
    auto s = icon.size;
    [icon drawInRect:NSMakeRect(round(x - s.width / 2), round(y - s.height / 2), s.width, s.height)
             fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1
       respectFlipped:YES hints:nil];
}
inline void shade(CGContextRef ctx, int y, int end) {
    CGFloat col[] = {.014, .032, .068, .82, .014, .032, .068, 0};
    auto cs = CGColorSpaceCreateDeviceRGB();
    auto g = CGGradientCreateWithColorComponents(cs, col, nullptr, 2);
    CGContextDrawLinearGradient(ctx, g, CGPointMake(0, y), CGPointMake(0, end), 0);
    CGGradientRelease(g);
    CGColorSpaceRelease(cs);
}
inline void paint(CGContextRef ctx, const Controls &app) {
    if (app.hide) return;
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    shade(ctx, 0, 99);
    shade(ctx, 900, 755);
    mark(ctx, 62, 54, 1.1);
    text(@"Bellworks", 99, 56, 34, white, NSFontWeightBold, 0);
    bool playing = app.run.running() && !app.paused;
    auto hover = app.hover();
    NSString *hint = nil;
    for (Button b : buttons) {
        float x = b.x, y = b.y;
        bool hot = b.action == hover;
        bool primary = b.action == Drop, selected = b.action == Follow && app.orbit.follow;
        CGRect rect = NSMakeRect(x - b.w / 2, y - b.h / 2, b.w, b.h);
        if (primary) {
            capsule(CGRectOffset(rect, 0, 3), 33, color(0x9c531a));
            capsule(rect, 33, color(hot ? 0xffd489 : amber), color(0xffdf99, .8));
            NSString *label = playing ? @"Pause" : app.paused ? @"Resume" :
                              app.run.phase == Phase::Done ? @"Drop again" : @"Drop marble";
            symbol(playing ? @"pause.fill" : @"play.fill", x - 95, y, 20, dark);
            text(label, x - 7, y, 24, dark, NSFontWeightBold);
            capsule(CGRectMake(x + 76, y - 13, 34, 26), 6, color(dark, .07), color(dark, .32));
            symbol(@"space", x + 93, y, 14, dark);
            if (hot) hint = @"Space";
        } else {
            capsule(rect, b.h / 2, color(selected ? 0x14484d : hot ? 0x384152 : 0x19212f, .94),
                    color(selected ? 0x6be2ce : white, selected ? .95 : hot ? .56 : .23));
        }
        switch (b.action) {
        case Follow:
            symbol(@"viewfinder.circle", x - 45, y, 23, selected ? 0x67eed1 : white);
            text(app.orbit.follow ? @"Following" : @"Follow", x + 16, y, 19, white, NSFontWeightSemibold);
            if (hot) hint = @"Follow the action  ·  F";
            break;
        case Home:
            symbol(@"house", x, y, 20, white);
            if (hot) hint = @"Reset view  ·  C";
            break;
        case Sound:
            symbol(app.muted ? @"speaker.slash.fill" : @"speaker.wave.2.fill", x, y, 20, white);
            if (hot) hint = app.muted ? @"Sound on  ·  M" : @"Mute  ·  M";
            break;
        case Speed:
            text(@(Controls::labels[app.rate]), x, y, 21, white, NSFontWeightSemibold);
            if (hot) hint = @"Change speed  ·  V";
            break;
        case Reset:
            symbol(@"arrow.counterclockwise", x, y, 23, white);
            if (hot) hint = @"Reset run  ·  R";
            break;
        default: break;
        }
        if (hot && hint && app.hoverTime > .32f && app.hoverTime < 2.6f) {
            float w = [hint sizeWithAttributes:@{NSFontAttributeName:
                [NSFont systemFontOfSize:16 weight:NSFontWeightSemibold]}].width + 32;
            float tx = min(x, 1578 - w / 2), ty = y < 100 ? 117 : 770;
            capsule(CGRectMake(tx - w/2, ty - 17, w, 34), 10, color(dark, .94));
            text(hint, tx, ty, 16, white, NSFontWeightSemibold);
        }
    }
    symbol(@"rotate.3d", 54, 837, 21, pale);
    text(@"Drag to orbit", 77, 837, 19, pale, NSFontWeightMedium, 0);
    symbol(@"magnifyingglass", 235, 837, 18, pale);
    text(@"Scroll to zoom", 255, 837, 19, pale, NSFontWeightMedium, 0);
    NSString *status = app.paused ? @"Paused" : @(phaseName(app.run.phase));
    float elapsed = max(0.f, app.run.time - max(0.f, app.run.bellAge));
    NSString *time = [NSString stringWithFormat:@"%05.2f s", elapsed];
    text(time, 1556, 837, 19, pale, NSFontWeightMedium, 1, true);
    float w = text(status, 1452, 837, 20, white, NSFontWeightSemibold, 1);
    dot(1434 - w, 837, 5, app.paused ? amber : 0x56e3bb);
    [NSGraphicsContext restoreGraphicsState];
}
} // namespace Panel
} // namespace Bellworks
