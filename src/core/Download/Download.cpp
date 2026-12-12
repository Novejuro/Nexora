#include "Download.hpp"

#include <array>
#include <fstream>
#include <memory>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#elif defined(__APPLE__)
#import <Foundation/Foundation.h>
#else
#include <libsoup/soup.h>
#endif

namespace Nexora::Download {
using std::runtime_error;

void receive(const std::string& url, const std::filesystem::path& temp, std::stop_token stop) {
    if (!url.starts_with("https://")) throw runtime_error("Expected an HTTPS address.");
    std::ofstream file(temp, std::ios::binary);
    if (!file) throw runtime_error("Cannot create temporary download.");
    size_t bytes = 0;
    auto write = [&](const void* data, size_t length) {
        if (stop.stop_requested()) throw runtime_error("Download canceled.");
        bytes += length;
        if (bytes > 268435456) throw runtime_error("Download exceeds size limit.");
        if (!file.write(static_cast<const char*>(data), length)) throw runtime_error("Cannot write download.");
    };
#ifdef _WIN32
    using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
    auto check = [](BOOL success) {
        if (!success) throw runtime_error("WinHTTP error " + std::to_string(GetLastError()));
    };
    static thread_local Handle session(WinHttpOpen(L"Nexora", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        nullptr, nullptr, 0), WinHttpCloseHandle);
    check(session != nullptr);
    check(WinHttpSetTimeouts(session.get(), 10000, 10000, 15000, 30000));
    std::wstring address(url.begin(), url.end());
    auto split = address.find(L'/', 8);
    if (split == std::wstring::npos) throw runtime_error("Invalid download address.");
    Handle connection(WinHttpConnect(session.get(), address.substr(8, split - 8).c_str(),
                                     INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle);
    check(connection != nullptr);
    Handle request(WinHttpOpenRequest(connection.get(), L"GET", address.c_str() + split,
        nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE), WinHttpCloseHandle);
    check(request != nullptr);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    check(WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)));
    check(WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0));
    check(WinHttpReceiveResponse(request.get(), nullptr));
    DWORD status = 0, length = sizeof(status);
    check(WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                              nullptr, &status, &length, nullptr));
    if (status != 200) throw runtime_error("HTTP " + std::to_string(status));
    std::array<char, 65536> buffer;
    for (;;) {
        DWORD count = 0;
        check(WinHttpReadData(request.get(), buffer.data(), buffer.size(), &count));
        if (!count) break;
        write(buffer.data(), count);
    }
#elif defined(__APPLE__)
    @autoreleasepool {
        NSURL* address = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
        NSURLRequest* request = [NSURLRequest requestWithURL:address
            cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
        auto done = dispatch_semaphore_create(0);
        __block bool success = false;
        NSString* path = [NSString stringWithUTF8String:temp.c_str()];
        file.close();
        NSURLSessionDownloadTask* task = [[NSURLSession sharedSession] downloadTaskWithRequest:request
            completionHandler:^(NSURL* local, NSURLResponse* response, NSError* error) {
                if (!error && [(NSHTTPURLResponse*)response statusCode] == 200 &&
                    [response.URL isEqual:address] && response.expectedContentLength <= 268435456) {
                    success = [[NSFileManager defaultManager] replaceItemAtURL:[NSURL fileURLWithPath:path]
                        withItemAtURL:local backupItemName:nil options:0 resultingItemURL:nullptr error:nullptr];
                }
                dispatch_semaphore_signal(done);
            }];
        [task resume];
        while (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC)))
            if (stop.stop_requested()) [task cancel];
        if (!success || std::filesystem::file_size(temp) > 268435456)
            throw runtime_error("HTTPS download failed.");
        return;
    }
#else
    using Session = std::unique_ptr<SoupSession, decltype(&g_object_unref)>;
    using Message = std::unique_ptr<SoupMessage, decltype(&g_object_unref)>;
    using Stream = std::unique_ptr<GInputStream, decltype(&g_object_unref)>;
    static thread_local Session session(soup_session_new(), g_object_unref);
    soup_session_set_timeout(session.get(), 30);
    Message message(soup_message_new("GET", url.c_str()), g_object_unref);
    if (!message) throw runtime_error("Invalid download address.");
    soup_message_add_flags(message.get(), SOUP_MESSAGE_NO_REDIRECT);
    Stream stream(soup_session_send(session.get(), message.get(), nullptr, nullptr), g_object_unref);
    if (!stream || soup_message_get_status(message.get()) != SOUP_STATUS_OK)
        throw runtime_error("HTTPS download failed.");
    std::array<char, 65536> buffer;
    for (;;) {
        auto count = g_input_stream_read(stream.get(), buffer.data(), buffer.size(), nullptr, nullptr);
        if (count < 0) throw runtime_error("Download interrupted.");
        if (!count) break;
        write(buffer.data(), count);
    }
#endif
    file.close();
    if (!file) throw runtime_error("Cannot save download.");
}
} // namespace Nexora::Download
