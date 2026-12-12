#include "platform/platform.hpp"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

#include <dispatch/dispatch.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace nvj::platform {

namespace {

NSString* toNs(const std::string& text) {
    NSString* value = [NSString stringWithUTF8String:text.c_str()];
    return value != nil ? value : @"";
}

std::string fromNs(NSString* text) {
    if (text == nil) {
        return std::string();
    }
    const char* utf8 = [text UTF8String];
    return utf8 != nullptr ? std::string(utf8) : std::string();
}

NSArray<NSString*>* extensionsOf(const std::string& patterns) {
    NSMutableArray<NSString*>* list = [NSMutableArray array];
    std::string current;
    auto flush = [&]() {
        std::string item = current;
        current.clear();
        const size_t dot = item.rfind('.');
        if (dot == std::string::npos) {
            return;
        }
        const std::string extension = item.substr(dot + 1);
        if (extension.empty() || extension == "*") {
            return;
        }
        [list addObject:toNs(extension)];
    };
    for (const char c : patterns) {
        if (c == ';' || c == ' ' || c == ',') {
            flush();
        } else {
            current += c;
        }
    }
    flush();
    return list;
}

void configurePanel(NSSavePanel* panel, PickKind kind, const std::string& title, const std::string& patterns, const std::string& start) {
    panel.title = toNs(title);
    panel.message = toNs(title);
    panel.canCreateDirectories = YES;
    NSArray<NSString*>* extensions = extensionsOf(patterns);
    if (kind != PickKind::Folder && extensions.count > 0) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        panel.allowedFileTypes = extensions;
#pragma clang diagnostic pop
    }
    if (!start.empty()) {
        std::error_code error;
        const std::filesystem::path path(start);
        if (std::filesystem::is_directory(path, error)) {
            panel.directoryURL = [NSURL fileURLWithPath:toNs(path.string()) isDirectory:YES];
        } else {
            const std::filesystem::path parent = path.parent_path();
            if (!parent.empty() && std::filesystem::is_directory(parent, error)) {
                panel.directoryURL = [NSURL fileURLWithPath:toNs(parent.string()) isDirectory:YES];
            }
            if (kind == PickKind::SaveFile && path.has_filename()) {
                panel.nameFieldStringValue = toNs(path.filename().string());
            }
        }
    }
    if (kind != PickKind::SaveFile) {
        NSOpenPanel* open = (NSOpenPanel*)panel;
        open.allowsMultipleSelection = NO;
        open.canChooseFiles = kind == PickKind::OpenFile;
        open.canChooseDirectories = kind == PickKind::Folder;
    }
}

NSSavePanel* makePanel(PickKind kind) {
    if (kind == PickKind::SaveFile) {
        return [NSSavePanel savePanel];
    }
    return [NSOpenPanel openPanel];
}

std::string chosenPath(NSSavePanel* panel) {
    NSURL* url = panel.URL;
    return url != nil ? fromNs(url.path) : std::string();
}

bool readFile(const std::string& path, std::vector<unsigned char>& data) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) {
        return false;
    }
    data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !data.empty();
}

}

std::string pickPath(PickKind kind, const std::string& title, const std::string&, const std::string& patterns, const std::string& start) {
    if ([NSThread isMainThread]) {
        @autoreleasepool {
            NSSavePanel* panel = makePanel(kind);
            configurePanel(panel, kind, title, patterns, start);
            if ([panel runModal] != NSModalResponseOK) {
                return std::string();
            }
            return chosenPath(panel);
        }
    }
    __block std::string result;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_main_queue(), ^{
        @autoreleasepool {
            NSSavePanel* panel = makePanel(kind);
            configurePanel(panel, kind, title, patterns, start);
            [NSApp activateIgnoringOtherApps:YES];
            [panel beginWithCompletionHandler:^(NSModalResponse response) {
                if (response == NSModalResponseOK) {
                    result = chosenPath(panel);
                }
                dispatch_semaphore_signal(done);
            }];
        }
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    return result;
}

bool openUrl(const std::string& url) {
    @autoreleasepool {
        NSURL* link = [NSURL URLWithString:toNs(url)];
        if (link == nil) {
            return false;
        }
        return [[NSWorkspace sharedWorkspace] openURL:link];
    }
}

bool openFolder(const std::string& path) {
    @autoreleasepool {
        NSURL* folder = [NSURL fileURLWithPath:toNs(path) isDirectory:YES];
        return [[NSWorkspace sharedWorkspace] openURL:folder];
    }
}

bool revealFile(const std::string& path) {
    @autoreleasepool {
        NSURL* file = [NSURL fileURLWithPath:toNs(path)];
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[file]];
        return true;
    }
}

bool copyImageToClipboard(const std::vector<unsigned char>&, int, int, const std::string& pngPath) {
    std::vector<unsigned char> png;
    if (!readFile(pngPath, png)) {
        return false;
    }
    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:png.data() length:png.size()];
        NSPasteboard* board = [NSPasteboard generalPasteboard];
        [board clearContents];
        BOOL ok = [board setData:data forType:NSPasteboardTypePNG];
        NSImage* image = [[NSImage alloc] initWithData:data];
        if (image != nil) {
            NSData* tiff = [image TIFFRepresentation];
            if (tiff != nil) {
                [board setData:tiff forType:NSPasteboardTypeTIFF];
            }
        }
        return ok == YES;
    }
}

bool readClipboardImage(ClipboardImage& out) {
    out = ClipboardImage{};
    @autoreleasepool {
        NSPasteboard* board = [NSPasteboard generalPasteboard];
        NSData* png = [board dataForType:NSPasteboardTypePNG];
        if (png == nil) {
            NSData* tiff = [board dataForType:NSPasteboardTypeTIFF];
            if (tiff != nil) {
                NSBitmapImageRep* bitmap = [NSBitmapImageRep imageRepWithData:tiff];
                if (bitmap != nil) {
                    png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                }
            }
        }
        if (png == nil || png.length == 0 || png.length > 128u * 1024u * 1024u) {
            return false;
        }
        const unsigned char* bytes = static_cast<const unsigned char*>(png.bytes);
        out.png.assign(bytes, bytes + png.length);
        return true;
    }
}

void preventAppNap() {
    static id activity = nil;
    if (activity != nil) {
        return;
    }
    activity = [[NSProcessInfo processInfo] beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical) reason:@"Live visuals are running"];
}

unsigned long clipboardChangeCount() {
    @autoreleasepool {
        return static_cast<unsigned long>([[NSPasteboard generalPasteboard] changeCount]);
    }
}

bool clipboardHasText() {
    @autoreleasepool {
        return [[NSPasteboard generalPasteboard] availableTypeFromArray:@[NSPasteboardTypeString]] != nil;
    }
}

}
