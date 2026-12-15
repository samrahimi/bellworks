#include "workshop/Import.h"
#include "workshop/Project.h"
#include "workshop/WorkshopUI.h"
#include "workshop/Wizard.h"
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
    bool extendingSelection() const override {
        auto flags = NSApp.currentEvent.modifierFlags;
        return flags & (NSEventModifierFlagShift | NSEventModifierFlagCommand);
    }
    void start() override {
        // Enable standard keyboard editing in the native socket and value fields.
        NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
        [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
        [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
        [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
        [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
        NSMenuItem *entry = [NSMenuItem new];
        [NSApp.mainMenu insertItem:entry atIndex:1];
        entry.submenu = edit;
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
            clipboard = {};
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
    void typeValue(const Param &param) override {
        NSAlert *dialog = [NSAlert new];
        dialog.messageText = @(param.label.c_str());
        dialog.informativeText =
            [NSString stringWithFormat:@"Choose a value from %g to %g in steps of %g.", param.low,
                                       param.high, param.step];
        NSTextField *field =
            [NSTextField textFieldWithString:[NSString stringWithFormat:@"%g", param.value]];
        field.frame = NSMakeRect(0, 0, 275, 26);
        dialog.accessoryView = field;
        dialog.window.initialFirstResponder = field;
        [dialog addButtonWithTitle:@"Apply"];
        [dialog addButtonWithTitle:@"Cancel"];
        while ([dialog runModal] == NSAlertFirstButtonReturn) {
            NSScanner *scanner = [NSScanner
                scannerWithString:[field.stringValue stringByReplacingOccurrencesOfString:@","
                                                                               withString:@"."]];
            double number = 0;
            if (![scanner scanDouble:&number] || !scanner.isAtEnd || !std::isfinite(number) ||
                number < param.low - 1.e-5 || number > param.high + 1.e-5 ||
                fabs(remainder(number - param.low, param.step)) > 1.e-5) {
                NSBeep();
                [field selectText:nil];
                continue;
            }
            float value = param.low + param.step * roundf((number - param.low) / param.step);
            if (fabs(value - param.value) < 1.e-5) return;
            string error =
                param.key == "height" ? moveHeight(value - param.value) : layout.adjust(param.key, value);
            if (error.empty())
                changed();
            else
                notify(error);
            return;
        }
    }
    void files(Tool which) override {
        if (which == Tool::JumpDemo) {
            string file = [resources stringByAppendingPathComponent:@"Examples/Six-unit jump.bellworks"]
                              .fileSystemRepresentation;
            Plan demo;
            string error;
            if (readPlan(demo, layout.lib, file, error) && (error = validate(demo, layout.lib)).empty()) {
                tab = page = 0;
                replace(std::move(demo));
                act(Tool::Check);
            } else
                notify(error);
            return;
        }
        if (which == Tool::Reload) return reload();
        if (which == Tool::Import) {
            if (shelf().size() >= 32)
                return alert(@"The custom library is full",
                             @"Move a part out of the Parts folder and reload before importing another.");
            string error;
            if (importPart(parts.fileSystemRepresentation, error)) {
                auto before = layout.lib;
                reload();
                auto items = shelf();
                for (size_t i = 0; i < items.size(); ++i) {
                    const auto &part = layout.lib[items[i]];
                    if (findType(before, part.id) >= 0) continue;
                    page = int(i / 8);
                    notify("Added " + part.name + " to Custom");
                    break;
                }
            } else if (!error.empty()) {
                alert(@"Could not import OBJ", @(error.c_str()));
            }
            return;
        }
        if (which == Tool::Help) {
            alert(@"Build a marble run",
                  @"Click New, then Start gate. Click tiles to extend the green outlet or drag them "
                  @"onto the table. Hold X to skip snapping. Connect a bell or dominoes to finish.\n\n"
                  @"Select a piece to edit its dimensions. Rise changes the outlet. Travel sets lift "
                  @"height. Use Q or E to rotate, [ or ] to raise or lower the connected run, and "
                  @"Z or Y to undo or redo. Click a value to type it.\n\n"
                  @"Shift-click or Command-click to add or remove pieces. Drag them together, or "
                  @"use Group (G) to keep them together. Groups can rotate and change height. "
                  @"Ungroup (G) to edit individual dimensions. V places another copy.\n\n"
                  @"K checks the track and shows jumps. Use the sliders button beside Test run for "
                  @"timed releases. Space drops or pauses. P tests from the selection or replays a "
                  @"run. Drag the speed graph to review it. B returns to building.\n\n"
                  @"Drag empty space to orbit. Right-drag to pan. Scroll to zoom. F follows the "
                  @"marble. T looks down in the workshop. C frames the board.\n\n"
                  @"Custom lets you import an OBJ or open the guide to scripting your own parts.");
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
        if (which == Tool::Decal) {
            NSOpenPanel *picker = [NSOpenPanel openPanel];
            picker.allowedContentTypes = @[ UTTypePNG, UTTypeJPEG ];
            picker.prompt = @"Add decal";
            if ([picker runModal] != NSModalResponseOK) return;
            string error;
            auto image = loadDecal(picker.URL.fileSystemRepresentation, error);
            if (!image) return alert(@"Could not open image", @(error.c_str()));
            layout.checkpoint();
            layout.plan.decal = std::move(image);
            changed();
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
