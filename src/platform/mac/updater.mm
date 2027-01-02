// New versions on the Mac: what src/update does on Windows. GitHub says which one is the last; the application comes in a zip, is checked and opened
// beside the data, and takes the place of this one when the game closes.
#import <CommonCrypto/CommonDigest.h>
#import <Foundation/Foundation.h>
#include "platform/mac/new_version.h"
#include "platform/mac/self.h"
#include "update/updater.h"
#include <atomic>
#include <mutex>

namespace {
    constexpr const char* kLast = "https://api.github.com/repos/20ch/Val-Macos/releases/latest";
    NSString* const kFile = @"Val-Macos-mac.zip";
    std::mutex door;
    std::filesystem::path ready;  // the new application, whole and checked

    std::filesystem::path folder() { return mac::home() / "update"; }

    // 2.01.00 after 2.00.00; what is not a number counts as 0
    bool isAfter(NSString* a, NSString* b) { return [a compare:b options:NSNumericSearch] == NSOrderedDescending; }

    bool run(const std::filesystem::path& program, const std::vector<std::string>& arguments) {
        const int p = mac::start(program, arguments, {}, "/dev/null");
        int code = 1;
        while (p > 0 && !mac::ended(p, code)) usleep(20000);
        return p > 0 && !code;
    }

    NSString* sumOf(NSString* file) {
        NSData* d = [NSData dataWithContentsOfFile:file options:NSDataReadingMappedIfSafe error:nil];
        unsigned char h[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(d.bytes, CC_LONG(d.length), h);
        NSMutableString* r = [NSMutableString stringWithString:@"sha256:"];
        for (const unsigned char c : h) [r appendFormat:@"%02x", c];
        return r;
    }
}

namespace update {
    struct Updater::State {
        std::mutex door;
        View view;
        NSString *address = nil, *sum = nil, *version = nil, *from = nil;
        NSURLSession* web = nil;
        NSURLSessionDownloadTask* task = nil;
        void fails(const char* why) {
            const std::lock_guard lock(door);
            view.stage = Failed;
            view.error = why;
        }
    };
}

// How much of it came, and the file when it is whole.
@interface Coming : NSObject <NSURLSessionDownloadDelegate>
@property (copy) void (^part)(int64_t done, int64_t all);
@property (copy) void (^end)(NSURL* file, NSError* e);
@end
@implementation Coming
- (void)URLSession:(NSURLSession*)s downloadTask:(NSURLSessionDownloadTask*)t didWriteData:(int64_t)n totalBytesWritten:(int64_t)done totalBytesExpectedToWrite:(int64_t)all { self.part(done, all); }
- (void)URLSession:(NSURLSession*)s downloadTask:(NSURLSessionDownloadTask*)t didFinishDownloadingToURL:(NSURL*)file {
    const NSInteger code = [t.response isKindOfClass:NSHTTPURLResponse.class] ? static_cast<NSHTTPURLResponse*>(t.response).statusCode : 200;
    if (code == 200) self.end(file, nil);
    else self.end(nil, [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadServerResponse userInfo:nil]);
}
- (void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)t didCompleteWithError:(NSError*)e {
    if (e) self.end(nil, e);
    [s finishTasksAndInvalidate];
}
@end

namespace update {
    Updater::Updater(std::filesystem::path, const std::string& version, Source source) : state_(std::make_shared<State>()) {
        state_->version = @(version.c_str());
        state_->from = source.isLocalTest ? @(source.url.c_str()) : @(kLast);
        std::error_code e;
        std::filesystem::remove_all(folder(), e);  // of a time it was left halfway
    }

    Updater::~Updater() { cancel(); }

    void Updater::check() {
        const auto s = state_;
        NSURLSessionConfiguration* how = NSURLSessionConfiguration.ephemeralSessionConfiguration;
        how.timeoutIntervalForRequest = 20;
        NSURLSession* web = [NSURLSession sessionWithConfiguration:how];
        [[web dataTaskWithURL:[NSURL URLWithString:s->from] completionHandler:^(NSData* data, NSURLResponse*, NSError*) {
            NSDictionary* said = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
            if (![said isKindOfClass:NSDictionary.class] || ![said[@"tag_name"] isKindOfClass:NSString.class] || ![said[@"assets"] isKindOfClass:NSArray.class]) return;
            NSString* last = said[@"tag_name"];
            if ([last hasPrefix:@"v"]) last = [last substringFromIndex:1];
            // the one of the program has a number more, which is not of the release
            NSArray* own = [s->version componentsSeparatedByString:@"."];
            if (!isAfter(last, [[own subarrayWithRange:NSMakeRange(0, MIN(own.count, 3ul))] componentsJoinedByString:@"."])) return;
            for (NSDictionary* a in said[@"assets"]) {
                if (![a[@"name"] isEqual:kFile] || ![a[@"browser_download_url"] isKindOfClass:NSString.class]) continue;
                const std::lock_guard lock(s->door);
                s->address = a[@"browser_download_url"];
                s->sum = [a[@"digest"] isKindOfClass:NSString.class] ? a[@"digest"] : nil;
                s->view.total = [a[@"size"] unsignedLongLongValue];
                s->view.version = last.UTF8String;
                s->view.stage = Offered;
            }
        }] resume];
        [web finishTasksAndInvalidate];
    }

    void Updater::start() {
        const auto s = state_;
        const std::lock_guard lock(s->door);
        if (!s->address || (s->view.stage != Offered && s->view.stage != Failed)) return;
        s->view.stage = Downloading;
        s->view.done = 0;
        s->view.error.clear();
        Coming* coming = [Coming new];
        coming.part = ^(int64_t done, int64_t) {
            const std::lock_guard l(s->door);
            s->view.done = uint64_t(done);
        };
        coming.end = ^(NSURL* file, NSError* e) {
            if (e) {
                if (e.code != NSURLErrorCancelled) s->fails("The download stopped. Check the connection.");
                return;
            }
            std::string version;
            {
                const std::lock_guard l(s->door);
                if (s->view.stage != Downloading) return;
                s->view.stage = Preparing;
                version = s->view.version;
            }
            std::error_code no;
            std::filesystem::remove_all(folder(), no);
            std::filesystem::create_directories(folder(), no);
            if (s->sum && ![sumOf(file.path) isEqual:s->sum]) return s->fails("The download came damaged.");
            const auto app = folder() / "Val-Macos.app";
            if (!run("/usr/bin/ditto", {"-x", "-k", file.path.UTF8String, folder().string()})) return s->fails("There is no space left on the disk.");
            NSBundle* made = [NSBundle bundleWithPath:@(app.c_str())];
            if (![made.bundleIdentifier isEqual:NSBundle.mainBundle.bundleIdentifier] || ![made.infoDictionary[@"CFBundleShortVersionString"] isEqual:@(version.c_str())]
                || !run("/usr/bin/codesign", {"--verify", "--deep", "--strict", app.string()}))
                return s->fails("The download came damaged.");
            {
                const std::lock_guard l(door);
                ready = app;
            }
            const std::lock_guard l(s->door);
            s->view.stage = Ready;
        };
        NSURLSession* web = [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.ephemeralSessionConfiguration delegate:coming delegateQueue:nil];
        s->task = [web downloadTaskWithURL:[NSURL URLWithString:s->address]];
        [s->task resume];
    }

    void Updater::cancel() {
        const std::lock_guard lock(state_->door);
        if (state_->view.stage != Downloading) return;
        [state_->task cancel];
        state_->task = nil;
        state_->view.stage = Offered;
    }

    Updater::View Updater::view() const {
        const std::lock_guard lock(state_->door);
        return state_->view;
    }

    std::string opened(const std::filesystem::path&) { return {}; }
}

void mac::placeVersion(bool opens) {
    const std::lock_guard lock(door);
    NSString* here = NSBundle.mainBundle.bundlePath;
    if (ready.empty() || ![here hasSuffix:@".app"]) return;
    // this one has to be closed first. If the new one cannot take its place, this one goes back to it
    const char* script = R"(while kill -0 "$1" 2>/dev/null; do sleep .1; done
old="$4/before.app"
if mv "$2" "$old"; then
    if mv "$3" "$2"; then rm -rf "$4"; else mv "$old" "$2"; fi
fi
[ "$5" = 1 ] && open -n "$2")";
    start("/bin/sh", {"-c", script, "sh", std::to_string(getpid()), here.UTF8String, ready.string(), folder().string(), opens ? "1" : "0"}, {}, "/dev/null");
}
