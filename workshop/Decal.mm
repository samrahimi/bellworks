#include "Decal.h"
#include "../Run.h"
#include <StageKit/modules/mesh/Mesh.h>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <cstring>
#include <stdexcept>
#include <sys/stat.h>

namespace Bellworks::Workshop {
struct Decal {
    int width, height;
    Meshes::Texture texture;
    string base64;
};

namespace {
constexpr size_t maxEdge = 1536, maxEncoded = 12 * 1024 * 1024;

// ImageIO can recover a partial image from a truncated stream. Check the end
// markers as well as its status before accepting an import or saved project.
CGImageRef thumbnail(NSData *data) {
    auto source = data ? CGImageSourceCreateWithData((__bridge CFDataRef)data, nullptr) : nullptr;
    if (!source) return nullptr;
    NSString *type = (__bridge NSString *)CGImageSourceGetType(source);
    constexpr uint8_t pngEnd[] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 174, 66, 96, 130};
    constexpr uint8_t jpgEnd[] = {0xff, 0xd9};
    auto endsWith = [&](const auto &end) {
        return data.length >= sizeof(end) &&
               memcmp((const uint8_t *)data.bytes + data.length - sizeof(end), end, sizeof(end)) == 0;
    };
    CGImageRef result = nullptr;
    if (([type isEqual:@"public.png"] && endsWith(pngEnd)) ||
        ([type isEqual:@"public.jpeg"] && endsWith(jpgEnd))) {
        NSDictionary *meta = CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr));
        auto w = [meta[(__bridge NSString *)kCGImagePropertyPixelWidth] unsignedLongLongValue];
        auto h = [meta[(__bridge NSString *)kCGImagePropertyPixelHeight] unsignedLongLongValue];
        if (w && h && w <= 32768 && h <= 32768 && w * h <= 100000000) {
            NSDictionary *opts = @{
                (__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways : @YES,
                (__bridge NSString *)kCGImageSourceCreateThumbnailWithTransform : @YES,
                (__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize : @(maxEdge),
                (__bridge NSString *)kCGImageSourceShouldCacheImmediately : @YES
            };
            result = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)opts);
            if (result && (CGImageSourceGetStatusAtIndex(source, 0) != kCGImageStatusComplete ||
                           CGImageGetWidth(result) > maxEdge || CGImageGetHeight(result) > maxEdge)) {
                CGImageRelease(result);
                result = nullptr;
            }
        }
    }
    CFRelease(source);
    return result;
}

// Export pixels once at import. This bakes in EXIF rotation and colour
// conversion, and leaves the original file's metadata out of shared projects.
string embeddedPNG(CGContextRef bitmap) {
    NSMutableData *png = [NSMutableData data];
    auto image = CGBitmapContextCreateImage(bitmap);
    if (!image) return {};
    auto dest = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)png,
                                                 CFSTR("public.png"), 1, nullptr);
    bool saved = false;
    if (dest) {
        CGImageDestinationAddImage(dest, image, nullptr);
        saved = CGImageDestinationFinalize(dest);
        CFRelease(dest);
    }
    CGImageRelease(image);
    if (!saved || png.length > maxEncoded / 4 * 3) return {};
    return [png base64EncodedStringWithOptions:0].UTF8String;
}

DecalPtr makeDecal(NSData *data, const string &encoded, string &error) {
    auto image = thumbnail(data);
    if (!image) {
        error = "Use a valid PNG or JPEG up to 100 megapixels";
        return {};
    }
    int w = int(CGImageGetWidth(image)), h = int(CGImageGetHeight(image));
    vector<uint8_t> rgba(w * h * 4);
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto bitmap = CGBitmapContextCreate(rgba.data(), w, h, 8, w * 4, space, kCGImageAlphaNoneSkipLast);
    CGColorSpaceRelease(space);
    if (!bitmap) {
        CGImageRelease(image);
        error = "Could not convert decal to sRGB";
        return {};
    }
    // StageKit's mesh textures are opaque. Flatten alpha against the base
    // paint, converting the renderer's linear colour to the bitmap's sRGB.
    CGRect rect = CGRectMake(0, 0, w, h);
    auto srgb = [](float c) { return c <= .0031308f ? 12.92f * c : 1.055f * powf(c, 1 / 2.4f) - .055f; };
    V paint = rgb(0x103346);
    CGContextSetRGBFillColor(bitmap, srgb(paint.x), srgb(paint.y), srgb(paint.z), 1);
    CGContextFillRect(bitmap, rect);
    CGContextDrawImage(bitmap, rect, image);
    CGImageRelease(image);
    string png = encoded.empty() ? embeddedPNG(bitmap) : encoded;
    CGContextRelease(bitmap);
    if (png.empty()) {
        error = "Could not embed decal in project";
        return {};
    }
    try {
        error.clear();
        return std::make_shared<Decal>(Decal{w, h, Meshes::Texture(w, h, rgba), std::move(png)});
    } catch (const std::exception &e) {
        error = e.what();
        return {};
    }
}
} // namespace

DecalPtr loadDecal(const string &path, string &error) {
    @autoreleasepool {
        struct stat info{};
        if (stat(path.c_str(), &info) || !S_ISREG(info.st_mode) ||
            info.st_size <= 0 || info.st_size > 64 * 1024 * 1024) {
            error = "Choose a PNG or JPEG file up to 64 MiB";
            return {};
        }
        NSString *file = [NSFileManager.defaultManager stringWithFileSystemRepresentation:path.c_str()
                                                                                  length:path.size()];
        return makeDecal([NSData dataWithContentsOfFile:file], {}, error);
    }
}

string encodeDecal(const DecalPtr &image) {
    return image ? image->base64 : string();
}

DecalPtr decodeDecal(const string &base64, string &error) {
    @autoreleasepool {
        if (base64.empty() || base64.size() > maxEncoded || base64.size() % 4) {
            error = "Invalid embedded decal size";
            return {};
        }
        NSData *text = [NSData dataWithBytes:base64.data() length:base64.size()];
        return makeDecal([[NSData alloc] initWithBase64EncodedData:text options:0], base64, error);
    }
}

void drawDecal(const DecalPtr &image, float width, float depth) {
    if (!image) return;
    // +X points right, -Z is up in the top view. Fit inside the brass trim.
    static const Meshes::Mesh surface({
        {{{-.5, 0, .5}, {0, 1, 0}, 0, 0}, {{.5, 0, .5}, {0, 1, 0}, 1, 0},
         {{.5, 0, -.5}, {0, 1, 0}, 1, 1}, {{-.5, 0, -.5}, {0, 1, 0}, 0, 1}},
        {0, 1, 2, 0, 2, 3}});
    float fit = min((width - .5f) / image->width, (depth - .5f) / image->height);
    push();
    move(0, table, 0);
    scale(fit * image->width, 1, fit * image->height);
    surface.draw(M(0xffffff, .47, .48), image->texture);
    pop();
}
} // namespace Bellworks::Workshop
