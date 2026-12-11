#pragma once

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
bool openurl_impl(const char* url) {
    CFURLRef cfurl = CFURLCreateWithBytes(NULL, (const UInt8 *)url, strlen(url), kCFStringEncodingUTF8, NULL);
    OSStatus status = LSOpenCFURLRef(cfurl, NULL);
    printf("here");
    CFRelease(cfurl);
    if (status != noErr) {
        // LSOpenCFURLRef() failed
        return false;
    }
    return true;
}
#endif

bool openurl(const char *url) {
    if (!url) return false;
#ifdef _WIN32
    // if ShellExecuteA succeeds, it returns a value greater than 32. 
    return (ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWDEFAULT) > 32);
#elif __APPLE__
    return openurl_impl(url);
#elif __EMSCRIPTEN__
    EM_ASM(window.open(UTF8ToString($0), "_blank"), url);
    return true;
#else // linux unimpl (see SDL3 SDL_sysurl unix impl for reference)
    return false;
    // pid_t pid = fork();
    // if (pid < 0) {
    //     perror("fork failed");
    //     return -1;
    // }
    // if (pid == 0) {
    //     // Child process: replace with xdg-open
    //     execlp("xdg-open", "xdg-open", url, (char *)NULL);
    //     // execlp only returns if an error occurred
    //     perror("execlp failed");
    //     _exit(1);
    // }
    // return true;
#endif
    return false;
}