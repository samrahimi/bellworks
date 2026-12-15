#include "Project.h"
#include "Decal.h"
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
    if (!std::isfinite(value) || value < low || value > high || fabs(index - round(index)) > 1.e-7)
        throw Failure("Invalid " + string(key.UTF8String) + " in project");
    return value;
}

Plan decode(NSDictionary *root, const Library &library) {
    if (![root isKindOfClass:NSDictionary.class]) throw Failure("Expected a Bellworks project");
    field(root, @"version", 1, 2, 1);
    Plan plan;
    plan.width = int(field(root, @"width", 8, 64, 2));
    plan.depth = int(field(root, @"depth", 8, 64, 2));
    if (root[@"marbles"]) plan.marbles = int(field(root, @"marbles", 1, 8, 1));
    if (root[@"interval"]) plan.interval = field(root, @"interval", 1, 15, .5);
    if (root[@"decal"]) {
        NSString *image = root[@"decal"];
        if (![image isKindOfClass:NSString.class] || !image.length || image.length > 12 * 1024 * 1024 ||
            ![image canBeConvertedToEncoding:NSASCIIStringEncoding])
            throw Failure("Invalid base decal");
        string why;
        plan.decal = decodeDecal(string(image.UTF8String, image.length), why);
        if (!plan.decal) throw Failure("Base decal · " + why);
    }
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
        Piece piece{type, p, int(field(record, @"dir", 0, 3, 1))};
        if (record[@"group"]) piece.group = int(field(record, @"group", 1, 160, 1));
        NSDictionary *values = record[@"settings"];
        if (values) {
            if (![values isKindOfClass:NSDictionary.class]) throw Failure("Invalid part settings");
            size_t found = 0;
            for (const auto &param : parameters(library[type])) {
                NSString *key = @(param.key.c_str());
                if (!values[key]) continue;
                ++found;
                auto why = configure(piece, library, param.key, field(values, key, -128, 128, .01));
                if (!why.empty()) throw Failure(why);
            }
            if (found != values.count) throw Failure("Unknown setting on " + library[type].name);
        }
        plan.pieces.push_back(std::move(piece));
    }
    return plan;
}
} // namespace

bool readPlan(Plan &out, const Library &library, const string &file, string &error) {
    @autoreleasepool {
        error.clear();
        struct stat info{};
        if (stat(file.c_str(), &info) || !S_ISREG(info.st_mode) || info.st_size > 13 * 1024 * 1024) {
            error = "Choose a project file up to 13 MiB";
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
            NSMutableDictionary *record = [@{
                @"id" : @(library[p.type].id.c_str()),
                @"x" : @(p.p.x),
                @"y" : @(p.p.y),
                @"z" : @(p.p.z),
                @"dir" : @(p.dir)
            } mutableCopy];
            if (p.group) record[@"group"] = @(p.group);
            if (p.shape) {
                NSMutableDictionary *settings = [NSMutableDictionary dictionary];
                for (const auto &param : parameters(p.part(library)))
                    settings[@(param.key.c_str())] = @(round(param.value * 100.) / 100.);
                record[@"settings"] = settings;
            }
            [pieces addObject:record];
        }
        NSMutableDictionary *root = [@{
            @"version" : @2,
            @"marbles" : @(plan.marbles),
            @"interval" : @(plan.interval),
            @"width" : @(plan.width),
            @"depth" : @(plan.depth),
            @"pieces" : pieces
        } mutableCopy];
        // Use exactly the reader's checks before replacing any existing file.
        try {
            decode(root, library);
        } catch (const Failure &e) {
            error = e.what();
            return false;
        }
        NSError *why = nil;
        // Decals have already been decoded and checked at import. Share their
        // compressed representation across undo states and repeated autosaves.
        if (plan.decal) root[@"decal"] = @(encodeDecal(plan.decal).c_str());
        auto opts =
            NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys | NSJSONWritingWithoutEscapingSlashes;
        NSData *data = [NSJSONSerialization dataWithJSONObject:root options:opts error:&why];
        if (!data || ![data writeToFile:@(file.c_str()) options:NSDataWritingAtomic error:&why]) {
            error = why.localizedDescription.UTF8String ?: "Cannot save project";
            return false;
        }
        return true;
    }
}
} // namespace Bellworks::Workshop
