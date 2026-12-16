#include "ProjectCodec.h"
#import <Foundation/Foundation.h>
#include <sys/stat.h>

namespace Bellworks::Workshop {
bool readPlan(Plan &out, const Library &library, const string &file, string &error) {
    @autoreleasepool {
        error.clear();
        struct stat info{};
        if (stat(file.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size <= 0 ||
            size_t(info.st_size) > ProjectCodec::maxBytes) {
            error = "Choose a project file up to 13 MiB";
            return false;
        }
        NSError *why = nil;
        NSData *data = [NSData dataWithContentsOfFile:@(file.c_str()) options:0 error:&why];
        if (!data) {
            error = why.localizedDescription.UTF8String ?: "Cannot read project";
            return false;
        }
        try {
            std::string_view text(static_cast<const char *>(data.bytes), data.length);
            out = ProjectCodec::parse(text, library, [](const string &encoded) {
                string detail;
                auto decal = decodeDecal(encoded, detail);
                if (!decal) throw ProjectCodec::Failure("Base decal · " + detail);
                return decal;
            });
            return true;
        } catch (const std::exception &e) {
            error = e.what();
            return false;
        }
    }
}

bool writePlan(const Plan &plan, const Library &library, const string &file, string &error) {
    @autoreleasepool {
        error.clear();
        try {
            string text = ProjectCodec::encode(plan, library);
            NSData *data = [NSData dataWithBytes:text.data() length:text.size()];
            NSError *why = nil;
            if (![data writeToFile:@(file.c_str()) options:NSDataWritingAtomic error:&why]) {
                error = why.localizedDescription.UTF8String ?: "Cannot save project";
                return false;
            }
            return true;
        } catch (const std::exception &e) {
            error = e.what();
            return false;
        }
    }
}
} // namespace Bellworks::Workshop
