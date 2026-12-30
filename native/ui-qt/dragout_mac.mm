// dragout_mac.mm — see dragout.h
#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QWidget>
#include <memory>
#include <sys/stat.h>
#include "dragout.h"
#include "dragfiles.h"
#include "uicommon.h"

// The type every Qt view registers for. Without it our own panels would not see the drag at all: Qt does not
// ask for promises.
static NSPasteboardType const kQtDragType = @"com.trolltech.qt.MimeTypeName";

@interface FscPromise : NSFilePromiseProvider
@end
@implementation FscPromise
- (NSArray<NSPasteboardType> *)writableTypesForPasteboard:(NSPasteboard *)pasteboard
{
  return [[super writableTypesForPasteboard:pasteboard] arrayByAddingObject:kQtDragType];
}
- (NSPasteboardWritingOptions)writingOptionsForType:(NSPasteboardType)type pasteboard:(NSPasteboard *)pasteboard
{
  return [type isEqualToString:kQtDragType] ? 0 : [super writingOptionsForType:type pasteboard:pasteboard];
}
- (id)pasteboardPropertyListForType:(NSPasteboardType)type
{
  if ([type isEqualToString:kQtDragType]) return [@"application/x-winscp-files" dataUsingEncoding:NSUTF8StringEncoding];
  return [super pasteboardPropertyListForType:type];
}
@end

// Keeps the promises of one drag. The provider's delegate is weak, so each provider holds it in its userInfo:
// it lives as long as the pasteboard can ask.
@interface FscKeeper : NSObject <NSFilePromiseProviderDelegate>
{
@public
  std::shared_ptr<dragout::Write> write;
  NSOperationQueue * queue;
}
@end
@implementation FscKeeper
- (void)dealloc
{
  // what `write` holds belongs to the UI thread; the last reference may go on any
  if (write && QCoreApplication::instance() != nullptr)
    QMetaObject::invokeMethod(QCoreApplication::instance(), [w = std::move(write)] {}, Qt::QueuedConnection);
}
- (NSString *)filePromiseProvider:(NSFilePromiseProvider *)provider fileNameForType:(NSString *)type
{
  return ((NSDictionary *)provider.userInfo)[@"name"];
}
- (NSOperationQueue *)operationQueueForFilePromiseProvider:(NSFilePromiseProvider *)provider { return queue; }
- (void)filePromiseProvider:(NSFilePromiseProvider *)provider writePromiseToURL:(NSURL *)url completionHandler:(void (^)(NSError *))completion
{
  const QString name = QString::fromNSString(((NSDictionary *)provider.userInfo)[@"name"]), path = QString::fromNSString(url.path);
  void (^reply)(NSError *) = [completion copy];
  // "Cancelled", whatever went wrong: the user hears of it from us, not twice
  const dragout::Done done = [reply](bool ok) { reply(ok ? nil : [NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil]); };
  if (QCoreApplication::instance() == nullptr) { done(false); return; }
  QMetaObject::invokeMethod(QCoreApplication::instance(), [w = write, name, path, done] { (*w)(name, path, done); }, Qt::QueuedConnection);
}
@end

@interface FscSource : NSObject <NSDraggingSource>
{
@public
  std::function<void()> ended;
  __weak NSView * view;
}
@end
static FscSource * gSource;        // the drag under way
@implementation FscSource
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context { return NSDragOperationCopy; }
- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)point operation:(NSDragOperation)operation
{
  // The system took the release of the button; Qt would think it is still pressed. Far outside, so nothing is clicked.
  NSView * v = view;
  if (v != nil)
    [v mouseUp:[NSEvent mouseEventWithType:NSEventTypeLeftMouseUp location:NSMakePoint(-10000, -10000) modifierFlags:0
                timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:v.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:0]];
  const std::function<void()> f = std::move(ended);
  gSource = nil;
  if (f) f();
}
@end

static NSArray<FscPromise *> * promises(const QList<dragout::Item> & items, const dragout::Write & write)
{
  FscKeeper * keeper = [FscKeeper new];
  keeper->write = std::make_shared<dragout::Write>(write);
  keeper->queue = [NSOperationQueue new];
  NSMutableArray * r = [NSMutableArray array];
  for (const dragout::Item & i : items)
  {
    UTType * type = i.directory ? UTTypeFolder : nil;
    NSString * extension = i.name.toNSString().pathExtension;
    if (type == nil && extension.length > 0) type = [UTType typeWithFilenameExtension:extension conformingToType:UTTypeData];
    if (type == nil) type = UTTypeData;
    FscPromise * p = [[FscPromise alloc] initWithFileType:type.identifier delegate:keeper];
    p.userInfo = @{ @"name": i.name.toNSString(), @"keeper": keeper };
    [r addObject:p];
  }
  return r;
}

namespace dragout {

bool start(QWidget * widget, const QList<Item> & items, const Write & write, const std::function<void()> & ended)
{
  if (items.isEmpty() || gSource != nil || uiScripted() || QGuiApplication::platformName() != "cocoa") return false;
  NSView * view = (__bridge NSView *)reinterpret_cast<void *>(widget->window()->winId());
  if (![view isKindOfClass:NSView.class] || view.window == nil) return false;
  NSEvent * event = NSApp.currentEvent;
  if (event == nil || event.type != NSEventTypeLeftMouseDragged || event.window != view.window)
    event = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDragged location:view.window.mouseLocationOutsideOfEventStream modifierFlags:0
             timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:view.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
  const NSPoint at = [view convertPoint:event.locationInWindow fromView:nil];
  NSArray<FscPromise *> * list = promises(items, write);
  NSMutableArray<NSDraggingItem *> * dragged = [NSMutableArray array];
  for (NSUInteger k = 0; k < list.count; ++k)
  {
    NSDraggingItem * d = [[NSDraggingItem alloc] initWithPasteboardWriter:list[k]];
    NSImage * image = nil;
    if (const QImage & icon = items[(qsizetype)k].icon; !icon.isNull())
    {
      CGImageRef c = icon.toCGImage();
      if (c != nullptr) { image = [[NSImage alloc] initWithCGImage:c size:NSMakeSize(32, 32)]; CGImageRelease(c); }
    }
    [d setDraggingFrame:NSMakeRect(at.x - 16, at.y - 16, 32, 32) contents:image];
    [dragged addObject:d];
  }
  FscSource * source = [FscSource new];
  source->ended = ended; source->view = view;
  gSource = source;
  NSDraggingSession * session = [view beginDraggingSessionWithItems:dragged event:event source:source];
  if (session == nil) { gSource = nil; return false; }
  session.draggingFormation = NSDraggingFormationStack;
  return true;
}

bool collect(const QList<Item> & items, const Write & write, const QString & dir, const std::function<void(const QStringList &)> & received)
{
  auto results = std::make_shared<QStringList>();
  const qsizetype total = items.size();
  if (total == 0) return false;
  for (FscPromise * p in promises(items, write))
  {
    const id<NSFilePromiseProviderDelegate> d = p.delegate;
    NSString * name = [d filePromiseProvider:p fileNameForType:p.fileType];
    NSURL * url = [[NSURL fileURLWithPath:dir.toNSString() isDirectory:YES] URLByAppendingPathComponent:name];
    [[d operationQueueForFilePromiseProvider:p] addOperationWithBlock:^{
      [d filePromiseProvider:p writePromiseToURL:url completionHandler:^(NSError * error) {
        const QString line = QString::fromNSString(name) + (error == nil ? "=" + QString::fromNSString(url.path) : "!" + QString::number(error.code));
        QMetaObject::invokeMethod(QCoreApplication::instance(), [=] { *results << line; if (results->size() == total) received(*results); }, Qt::QueuedConnection);
      }];
    }];
  }
  return true;
}

// The system's own place for this, on the same volume: nothing shows up beside the user's files (nor in a
// folder that is synchronized to a cloud) before it is complete, and what a crash leaves is cleaned up.
QString staging(const QString & dir, QString & error)
{
  NSURL * url = [NSFileManager.defaultManager URLForDirectory:NSItemReplacementDirectory inDomain:NSUserDomainMask
                 appropriateForURL:[NSURL fileURLWithPath:dir.toNSString() isDirectory:YES] create:YES error:nil];
  if (url != nil)
  {
    struct stat a, b;
    const QString path = QString::fromNSString(url.path);
    if (::stat(s8(path).c_str(), &a) == 0 && ::stat(s8(dir).c_str(), &b) == 0 && a.st_dev == b.st_dev) return path;
    dragfiles::discard(s8(path));
  }
  std::string e; const std::string r = dragfiles::stagingIn(s8(dir), e);
  error = u8(e); return u8(r);
}

} // namespace dragout
