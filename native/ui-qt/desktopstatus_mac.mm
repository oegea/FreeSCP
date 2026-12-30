// desktopstatus_mac.mm — see desktopstatus.h: NSDockTile and UserNotifications
#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>
#include <QCoreApplication>
#include "desktopstatus.h"

static std::function<void()> gClicked;

@interface FscDockView : NSView
@property(nonatomic) int percent;
@end
@implementation FscDockView
- (void)drawRect:(NSRect)dirty
{
  const NSRect all = self.bounds;
  // (no NSApp in the offscreen runs of the tests)
  NSImage * icon = NSApp != nil ? NSApp.applicationIconImage : [NSWorkspace.sharedWorkspace iconForFile:NSBundle.mainBundle.bundlePath];
  [icon drawInRect:all];
  const CGFloat u = all.size.width / 128;                                     // the Dock's icons are 128 x 128
  const NSRect bar = NSMakeRect(12 * u, 10 * u, 104 * u, 14 * u);
  NSBezierPath * back = [NSBezierPath bezierPathWithRoundedRect:bar xRadius:7 * u yRadius:7 * u];
  [[NSColor colorWithWhite:0 alpha:0.65] setFill]; [back fill];
  [[NSColor colorWithWhite:1 alpha:0.85] setStroke]; back.lineWidth = 1.5 * u; [back stroke];
  const NSRect inner = NSInsetRect(bar, 2.5 * u, 2.5 * u);
  const CGFloat w = MAX(inner.size.height, inner.size.width * MIN(100, MAX(0, self.percent)) / 100);
  [NSColor.whiteColor setFill];
  [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(inner.origin.x, inner.origin.y, w, inner.size.height) xRadius:4.5 * u yRadius:4.5 * u] fill];
}
@end

@interface FscNotificationDelegate : NSObject <UNUserNotificationCenterDelegate>
@end
@implementation FscNotificationDelegate
- (void)userNotificationCenter:(UNUserNotificationCenter *)center didReceiveNotificationResponse:(UNNotificationResponse *)response
         withCompletionHandler:(void (^)(void))completionHandler
{
  if ([response.actionIdentifier isEqualToString:UNNotificationDefaultActionIdentifier] && QCoreApplication::instance() != nullptr)
    QMetaObject::invokeMethod(QCoreApplication::instance(), [] { if (gClicked) gClicked(); }, Qt::QueuedConnection);
  completionHandler();
}
@end

// currentNotificationCenter throws for a program that is not in an application bundle
static UNUserNotificationCenter * center()
{
  if (NSBundle.mainBundle.bundleIdentifier == nil || ![NSBundle.mainBundle.bundlePath hasSuffix:@".app"]) return nil;
  @try { return UNUserNotificationCenter.currentNotificationCenter; }
  @catch (NSException *) { return nil; }
}
static NSString * const kQueueNotification = @"queue";      // one: a newer one takes the place of the last

namespace desktopstatus {

void install(const std::function<void()> & clicked)
{
  static FscNotificationDelegate * delegate;                // the center does not retain it
  gClicked = clicked;
  delegate = [FscNotificationDelegate new];
  center().delegate = delegate;
}

void progress(int unfinished, int percent)
{
  static FscDockView * view;
  static int shownCount = 0, shownPercent = -1;
  if (unfinished == shownCount && (unfinished == 0 || percent == shownPercent)) return;
  shownCount = unfinished; shownPercent = percent;
  NSDockTile * tile = NSApp.dockTile;
  if (unfinished > 0 && view == nil) { view = [[FscDockView alloc] initWithFrame:NSMakeRect(0, 0, tile.size.width, tile.size.height)]; tile.contentView = view; }
  if (unfinished == 0) { view = nil; tile.contentView = nil; }
  view.percent = percent;
  tile.badgeLabel = unfinished > 0 ? [NSString stringWithFormat:@"%d", unfinished] : nil;
  [tile display];
}

void notify(const QString & title, const QString & text)
{
  UNUserNotificationCenter * c = center();
  if (c == nil) return;
  UNMutableNotificationContent * content = [UNMutableNotificationContent new];
  content.title = title.toNSString(); content.body = text.toNSString();
  // Asks the first time only; afterwards it answers with what the user has decided.
  [c requestAuthorizationWithOptions:UNAuthorizationOptionAlert | UNAuthorizationOptionBadge completionHandler:^(BOOL granted, NSError *) {
    if (granted) [c addNotificationRequest:[UNNotificationRequest requestWithIdentifier:kQueueNotification content:content trigger:nil] withCompletionHandler:nil];
  }];
}

void withdraw() { [center() removeDeliveredNotificationsWithIdentifiers:@[ kQueueNotification ]]; }

QImage picture(int percent, int size)
{
  FscDockView * v = [[FscDockView alloc] initWithFrame:NSMakeRect(0, 0, size, size)];
  v.percent = percent;
  QImage image(size, size, QImage::Format_RGBA8888_Premultiplied);
  image.fill(Qt::transparent);
  CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
  CGContextRef cg = CGBitmapContextCreate(image.bits(), (size_t)size, (size_t)size, 8, (size_t)image.bytesPerLine(), rgb, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
  CGColorSpaceRelease(rgb);
  if (cg == nullptr) return QImage();
  [NSGraphicsContext saveGraphicsState];
  NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:cg flipped:NO];
  [v drawRect:v.bounds];
  [NSGraphicsContext restoreGraphicsState];
  CGContextRelease(cg);
  return image;
}

} // namespace desktopstatus
