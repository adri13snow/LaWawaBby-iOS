// iOS: sesión de audio, eventos del sistema y zona segura.
// Este archivo se compila con ARC (-fobjc-arc, ver CMakeLists.txt).
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>

#include "IosPlatform.h"

#include <utility>

namespace {

std::function<void(nd::ios::AudioEvent)> g_handler;
id g_interruptionObserver = nil;
id g_routeObserver = nil;

void emitEvent(nd::ios::AudioEvent e)
{
    if (g_handler) g_handler(e);
}

void installObserversOnce()
{
    if (g_interruptionObserver) return;
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];

    g_interruptionObserver = [nc addObserverForName:AVAudioSessionInterruptionNotification
                                             object:[AVAudioSession sharedInstance]
                                              queue:[NSOperationQueue mainQueue]
                                         usingBlock:^(NSNotification *note) {
        const NSUInteger type = [note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue];
        if (type == AVAudioSessionInterruptionTypeBegan) {
            emitEvent(nd::ios::AudioEvent::InterruptionBegan);
        } else {
            const NSUInteger opts = [note.userInfo[AVAudioSessionInterruptionOptionKey] unsignedIntegerValue];
            if (opts & AVAudioSessionInterruptionOptionShouldResume)
                emitEvent(nd::ios::AudioEvent::InterruptionEnded);
        }
    }];

    g_routeObserver = [nc addObserverForName:AVAudioSessionRouteChangeNotification
                                      object:[AVAudioSession sharedInstance]
                                       queue:[NSOperationQueue mainQueue]
                                  usingBlock:^(NSNotification *note) {
        const NSUInteger reason = [note.userInfo[AVAudioSessionRouteChangeReasonKey] unsignedIntegerValue];
        if (reason == AVAudioSessionRouteChangeReasonOldDeviceUnavailable)
            emitEvent(nd::ios::AudioEvent::RouteLost);
    }];
}

UIWindow *findWindow()
{
    for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) continue;
        UIWindowScene *ws = (UIWindowScene *)scene;
        for (UIWindow *w in ws.windows)
            if (w.isKeyWindow) return w;
        if (ws.windows.count > 0) return ws.windows.firstObject;
    }
    // Apps sin escenas (ciclo de vida clásico, como el que usa Qt)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    NSArray<UIWindow *> *windows = [UIApplication sharedApplication].windows;
#pragma clang diagnostic pop
    for (UIWindow *w in windows)
        if (w.isKeyWindow) return w;
    return windows.firstObject;
}

} // namespace

namespace nd::ios {

void configureAudioSession()
{
    AVAudioSession *session = [AVAudioSession sharedInstance];
    NSError *error = nil;
    if (![session setCategory:AVAudioSessionCategoryPlayback error:&error])
        NSLog(@"AudioSession category error: %@", error);
    error = nil;
    if (![session setActive:YES error:&error])
        NSLog(@"AudioSession activate error: %@", error);
}

Insets safeAreaInsets()
{
    Insets out;
    UIWindow *window = findWindow();
    if (!window) return out;
    const UIEdgeInsets i = window.safeAreaInsets;
    out.top = i.top;
    out.left = i.left;
    out.bottom = i.bottom;
    out.right = i.right;
    out.valid = true;
    return out;
}

void setAudioEventHandler(std::function<void(AudioEvent)> handler)
{
    g_handler = std::move(handler);
    if (g_handler) installObserversOnce();
}

} // namespace nd::ios
