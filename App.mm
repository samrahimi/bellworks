#include "workshop/Import.h"
#include "workshop/Project.h"
#include "workshop/WorkshopUI.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace Bellworks::Workshop {
struct MarbleRun final : WorkshopUI {
    NSString *support = nil;
    NSString *parts = nil;
    NSString *resources = nil;
    string autosave;
    bool canSave = true;

    Library library(vector<string> &errors) {
        Library result = builtins();
        loadParts(result, [resources stringByAppendingPathComponent:@"Parts"].fileSystemRepresentation,
                  errors);
        loadParts(result, parts.fileSystemRepresentation, errors);
        return result;
    }
    void start() override {
        sound.start();
        auto fm = NSFileManager.defaultManager;
        support =
            [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES)
                    .firstObject stringByAppendingPathComponent:@"Bellworks"];
        parts = [support stringByAppendingPathComponent:@"Parts"];
        resources = NSBundle.mainBundle.resourcePath;
        if (![fm fileExistsAtPath:[resources stringByAppendingPathComponent:@"Parts"]])
            resources = fm.currentDirectoryPath;
        NSError *why = nil;
        canSave = [fm createDirectoryAtPath:parts
                withIntermediateDirectories:YES
                                 attributes:nil
                                      error:&why];
        NSString *draft = [support stringByAppendingPathComponent:@"workspace.bellworks"];
        autosave = draft.fileSystemRepresentation;
        vector<string> errors;
        layout.lib = library(errors);
        layout.plan = starter(layout.lib);
        if ([fm fileExistsAtPath:draft]) {
            Plan loaded;
            string error;
            if (readPlan(loaded, layout.lib, autosave, error) &&
                (error = validate(loaded, layout.lib)).empty())
                layout.plan = std::move(loaded);
            else {
                // Leave a draft with missing dependencies intact for recovery.
                canSave = false;
                errors.push_back("Draft preserved · use Save to keep new work. " + error);
            }
        }
        initialize();
        thumbs = makeThumbnails(*this);
        if (!errors.empty())
            notify(errors.back());
        else if (!canSave)
            notify("Automatic save unavailable · use Save to keep your work");
    }
    void remember() override {
        string error;
        if (!canSave || !writePlan(layout.plan, layout.lib, autosave, error))
            notify("Automatic save unavailable · use Save to keep your work");
    }
    void reload() {
        vector<string> errors;
        Library loaded = library(errors);
        // Rebind the current table and the entire undo stack by stable ID.
        auto copy = layout;
        auto remap = [&](Plan &plan) -> string {
            for (auto &p : plan.pieces) {
                auto &id = layout.lib[p.type].id;
                int type = findType(loaded, id);
                if (type < 0) return "Missing part " + id;
                p.type = type;
            }
            return validate(plan, loaded);
        };
        string error = remap(copy.plan);
        for (auto *list : {&copy.past, &copy.future}) {
            for (auto &entry : *list)
                if (error.empty()) error = remap(entry.plan);
        }
        if (error.empty()) {
            copy.lib = std::move(loaded);
            layout = std::move(copy);
            gallery.load(layout.lib);
            thumbs = makeThumbnails(*this);
            prepare(false);
            page = 0;
            notify("Parts reloaded");
        } else {
            errors.insert(
                errors.begin(),
                "Library unchanged. A part in this project or its history could not be replaced. " +
                    error);
        }
        if (!errors.empty()) {
            NSMutableArray *notes = [NSMutableArray array];
            for (const auto &e : errors) [notes addObject:@(e.c_str())];
            alert(@"Check the part folders", [notes componentsJoinedByString:@"\n"]);
        }
    }
    static void alert(NSString *title, NSString *detail) {
        NSAlert *a = [NSAlert new];
        a.messageText = title;
        a.informativeText = detail;
        [a runModal];
    }
    void files(Tool which) override {
        if (which == Tool::Reload) return reload();
        if (which == Tool::Help) {
            alert(@"Build a marble run",
                  @"Click New, then Start gate. Click tiles to connect them to the green outlet. Place "
                  @"a booster before a loop. End with a bell or dominoes.\n\n"
                  @"Drag a part from the library or move one on the table. Outlets snap to the new "
                  @"piece. Hold X for free placement. Select a piece to rotate (Q or E), change the "
                  @"height of connected pieces ([ or ]) or delete it. Z undoes and Y redoes.\n\n"
                  @"Drag empty space to orbit. Right-drag to pan. Scroll to zoom. T looks down and C "
                  @"frames the board.\n\n"
                  @"Space tests or pauses the run. F tracks the marble. B returns to the workshop. Save "
                  @"creates a portable project file. The OBJ tab includes a guide for making your own "
                  @"parts.");
            return;
        }
        if (which == Tool::Folder || which == Tool::Guide) {
            NSString *path = which == Tool::Folder
                                 ? parts
                                 : [resources stringByAppendingPathComponent:@"CUSTOM_PARTS.md"];
            if (![NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:path]])
                notify("Could not open " + string(path.UTF8String));
            return;
        }
        bool save = which == Tool::Save;
        NSSavePanel *picker = save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
        picker.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"bellworks"] ];
        if (save) picker.nameFieldStringValue = @"Marble run.bellworks";
        if ([picker runModal] != NSModalResponseOK) return;
        string path = picker.URL.fileSystemRepresentation, error;
        if (save) {
            if (writePlan(layout.plan, layout.lib, path, error)) notify("Project saved");
        } else {
            Plan plan;
            if (readPlan(plan, layout.lib, path, error) && (error = validate(plan, layout.lib)).empty())
                replace(std::move(plan));
        }
        if (!error.empty())
            alert(save ? @"Could not save project" : @"Could not open project", @(error.c_str()));
    }
};
} // namespace Bellworks::Workshop

#ifndef BELLWORKS_TEST
int main() {
    Bellworks::Workshop::MarbleRun game;
    return StageKit::runWindow(game, "Bellworks", {}, 2048);
}
#endif
