#include "Project.h"
#import <Foundation/Foundation.h>
#include <stdexcept>
#include <sys/stat.h>

namespace Bellworks::Workshop {
namespace {
using Failure = std::runtime_error;

double field(NSDictionary *entry, NSString *key, double low, double high, double step) {
    NSNumber *number = entry[key];
    if (![number isKindOfClass:NSNumber.class] ||
        CFGetTypeID((__bridge CFTypeRef)number) == CFBooleanGetTypeID())
        throw Failure("Expected a number for " + string(key.UTF8String));
    double value = number.doubleValue;
    double index = (value - low) / step;
    if (!std::isfinite(value) || value < low || value > high || index != round(index))
        throw Failure("Invalid " + string(key.UTF8String) + " in project");
    return value;
}

Plan decode(NSDictionary *root, const Library &library) {
    if (![root isKindOfClass:NSDictionary.class]) throw Failure("Expected a Bellworks project");
    field(root, @"version", 1, 1, 1);
    Plan plan;
    plan.width = int(field(root, @"width", 8, 64, 2));
    plan.depth = int(field(root, @"depth", 8, 64, 2));
    NSArray *records = root[@"pieces"];
    if (![records isKindOfClass:NSArray.class] || records.count > 160)
        throw Failure("Expected a list of up to 160 pieces");

    bool hasGate = false;
    for (NSDictionary *record in records) {
        if (![record isKindOfClass:NSDictionary.class]) throw Failure("Invalid piece entry");
        NSString *name = record[@"id"];
        if (![name isKindOfClass:NSString.class] || !name.length || name.length > 55 ||
            [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location != NSNotFound)
            throw Failure("Invalid part ID");
        int type = findType(library, name.UTF8String);
        if (type < 0) throw Failure("Missing part " + string(name.UTF8String));
        if (library[type].kind == Kind::Start) {
            if (hasGate) throw Failure("Only one start gate is allowed");
            hasGate = true;
        }
        V p(field(record, @"x", -32, 32, .5), field(record, @"y", 1.25, 24.25, .5),
            field(record, @"z", -32, 32, .5));
        plan.pieces.push_back({type, p, int(field(record, @"dir", 0, 3, 1))});
    }
    return plan;
}
} // namespace

bool readPlan(Plan &out, const Library &library, const string &file, string &error) {
    @autoreleasepool {
        error.clear();
        struct stat info{};
        if (stat(file.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size > 512 * 1024) {
            error = "Choose a project file up to 512 KiB";
            return false;
        }
        NSError *why = nil;
        NSData *data = [NSData dataWithContentsOfFile:@(file.c_str()) options:0 error:&why];
        id root = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:&why] : nil;
        if (!root) {
            error = why.localizedDescription.UTF8String ?: "Cannot read project";
            return false;
        }
        try {
            out = decode(root, library);
            return true;
        } catch (const Failure &e) {
            error = e.what();
            return false;
        }
    }
}

bool writePlan(const Plan &plan, const Library &library, const string &file, string &error) {
    @autoreleasepool {
        error.clear();
        NSMutableArray *pieces = [NSMutableArray array];
        for (const auto &p : plan.pieces) {
            if (p.type < 0 || p.type >= int(library.size())) {
                error = "Unknown piece type";
                return false;
            }
            [pieces addObject:@{
                @"id" : @(library[p.type].id.c_str()),
                @"x" : @(p.p.x),
                @"y" : @(p.p.y),
                @"z" : @(p.p.z),
                @"dir" : @(p.dir)
            }];
        }
        NSDictionary *root =
            @{@"version" : @1,
              @"width" : @(plan.width),
              @"depth" : @(plan.depth),
              @"pieces" : pieces};
        // Use exactly the reader's checks before replacing any existing file.
        try {
            decode(root, library);
        } catch (const Failure &e) {
            error = e.what();
            return false;
        }
        NSError *why = nil;
        auto opts = NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys;
        NSData *data = [NSJSONSerialization dataWithJSONObject:root options:opts error:&why];
        if (!data || ![data writeToFile:@(file.c_str()) options:NSDataWritingAtomic error:&why]) {
            error = why.localizedDescription.UTF8String ?: "Cannot save project";
            return false;
        }
        return true;
    }
}
} // namespace Bellworks::Workshop
