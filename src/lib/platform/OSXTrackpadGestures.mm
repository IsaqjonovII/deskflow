/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXTrackpadGestures.h"

#include "base/Log.h"

#include <cmath>
#include <dlfcn.h>
#include <mutex>
#include <set>

//
// TrackpadSwipeRecognizer
//

TrackpadSwipeRecognizer::TrackpadSwipeRecognizer() : TrackpadSwipeRecognizer(Config{})
{
  // do nothing
}

TrackpadSwipeRecognizer::TrackpadSwipeRecognizer(const Config &config) : m_config(config)
{
  // do nothing
}

bool TrackpadSwipeRecognizer::feed(const Contact *contacts, int count, double timestamp, TrackpadSwipe &swipe)
{
  if (count < 2) {
    // gesture over: a two-finger contact is judged as a whole once the fingers lift
    const bool navigate = m_tracking && !m_fired && m_fingers == 2 && isNavigateFlick(swipe);
    m_tracking = false;
    m_fired = false;
    return navigate;
  }

  double x = 0.0;
  double y = 0.0;
  for (int i = 0; i < count; ++i) {
    x += contacts[i].x;
    y += contacts[i].y;
  }
  x /= count;
  y /= count;
  const double spread = std::hypot(contacts[1].x - contacts[0].x, contacts[1].y - contacts[0].y);

  // (re)start measuring when the gesture begins or fingers land or lift,
  // as the centroid jumps then; a gesture that already fired stays fired
  if (!m_tracking || count != m_fingers) {
    m_tracking = true;
    m_fingers = count;
    m_startX = x;
    m_startY = y;
    m_startTime = timestamp;
    m_startSpread = spread;
  }
  m_lastX = x;
  m_lastY = y;
  m_lastTime = timestamp;
  m_lastSpread = spread;

  if (m_fired || count < 3) {
    return false;
  }

  // three/four fingers: fire as soon as the swipe direction is clear
  const bool three = (count == 3);
  const bool desktop = three ? m_config.desktopThreeFinger : m_config.desktopFourFinger;
  const bool navigate = three && m_config.navigateThreeFinger;
  const bool overview = three ? m_config.overviewThreeFinger : m_config.overviewFourFinger;
  const double dx = x - m_startX;
  const double dy = y - m_startY;
  if ((desktop || navigate) && std::fabs(dx) >= kDesktopDistance && std::fabs(dx) >= 2.0 * std::fabs(dy)) {
    if (desktop) {
      // content follows the fingers: swiping left reveals the desktop on the right
      swipe = dx < 0 ? TrackpadSwipe::DesktopNext : TrackpadSwipe::DesktopPrevious;
    } else {
      swipe = dx > 0 ? TrackpadSwipe::Back : TrackpadSwipe::Forward;
    }
    m_fired = true;
    return true;
  }
  if (overview && dy >= kDesktopDistance && dy >= 2.0 * std::fabs(dx)) {
    swipe = TrackpadSwipe::Overview;
    m_fired = true;
    return true;
  }
  return false;
}

bool TrackpadSwipeRecognizer::isNavigateFlick(TrackpadSwipe &swipe) const
{
  if (!m_config.navigateTwoFinger) {
    return false;
  }
  const double dx = m_lastX - m_startX;
  const double dy = m_lastY - m_startY;
  const double seconds = m_lastTime - m_startTime;
  if (seconds <= 0.0 || seconds > kNavigateMaxSeconds) {
    return false;
  }
  // both fingers must travel together: a pinch, or one finger moving next to a
  // resting thumb, also moves the centroid but changes the spread as much
  if (std::fabs(m_lastSpread - m_startSpread) > std::fabs(dx)) {
    return false;
  }
  if (std::fabs(dx) < kNavigateDistance || std::fabs(dx) < 2.0 * std::fabs(dy) ||
      std::fabs(dx) / seconds < kNavigateMinSpeed) {
    return false;
  }
  // as on macOS: fingers moving right go back
  swipe = dx > 0 ? TrackpadSwipe::Back : TrackpadSwipe::Forward;
  return true;
}

//
// MultitouchSupport (private framework, resolved at runtime)
//

namespace {

struct MTPoint
{
  float x;
  float y;
};

struct MTReadout
{
  MTPoint position;
  MTPoint velocity;
};

// layout used by every MultitouchSupport client since macOS 10.5
struct MTTouch
{
  int frame;
  double timestamp;
  int identifier;
  int state;
  int fingerId;
  int handId;
  MTReadout normalized;
  float size;
  int zero1;
  float angle;
  float majorAxis;
  float minorAxis;
  MTReadout absolute;
  int zero2[2];
  float density;
};
static_assert(sizeof(MTTouch) == 96, "MTTouch layout");

// contact states that mean the finger is on the surface
constexpr int kMTTouchStateMakeTouch = 3;
constexpr int kMTTouchStateTouching = 4;
constexpr int kMaxContacts = 16;

using MTDeviceRef = void *;
using MTFrameCallback = int (*)(MTDeviceRef, const MTTouch *, int, double, int, void *);

struct MultitouchApi
{
  CFMutableArrayRef (*createList)() = nullptr;
  void (*registerCallback)(MTDeviceRef, MTFrameCallback, void *) = nullptr;
  void (*unregisterCallback)(MTDeviceRef, MTFrameCallback) = nullptr;
  int (*startDevice)(MTDeviceRef, int) = nullptr;
  int (*stopDevice)(MTDeviceRef) = nullptr;

  bool valid() const
  {
    return createList && registerCallback && unregisterCallback && startDevice && stopDevice;
  }
};

const MultitouchApi &multitouchApi()
{
  static const MultitouchApi api = [] {
    MultitouchApi result;
    void *lib = dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport", RTLD_LAZY);
    if (lib == nullptr) {
      return result;
    }
    result.createList = reinterpret_cast<decltype(result.createList)>(dlsym(lib, "MTDeviceCreateList"));
    result.registerCallback =
        reinterpret_cast<decltype(result.registerCallback)>(dlsym(lib, "MTRegisterContactFrameCallbackWithRefcon"));
    result.unregisterCallback =
        reinterpret_cast<decltype(result.unregisterCallback)>(dlsym(lib, "MTUnregisterContactFrameCallback"));
    result.startDevice = reinterpret_cast<decltype(result.startDevice)>(dlsym(lib, "MTDeviceStart"));
    result.stopDevice = reinterpret_cast<decltype(result.stopDevice)>(dlsym(lib, "MTDeviceStop"));
    return result;
  }();
  return api;
}

// Live instances. A frame callback can still be running on a MultitouchSupport
// thread after its callback is unregistered, so callbacks only reach an instance
// while it is listed here, under this lock, and stop() unlists it under the same lock.
std::mutex g_instancesMutex;
std::set<OSXTrackpadGestures *> g_instances;

int contactFrameCallback(MTDeviceRef device, const MTTouch *touches, int count, double timestamp, int, void *refcon)
{
  TrackpadSwipeRecognizer::Contact contacts[kMaxContacts];
  int touching = 0;
  for (int i = 0; i < count && touching < kMaxContacts; ++i) {
    if (touches[i].state == kMTTouchStateMakeTouch || touches[i].state == kMTTouchStateTouching) {
      contacts[touching++] = {touches[i].normalized.position.x, touches[i].normalized.position.y};
    }
  }

  std::lock_guard lock(g_instancesMutex);
  auto instance = static_cast<OSXTrackpadGestures *>(refcon);
  if (g_instances.contains(instance)) {
    instance->onFrame(device, contacts, touching, timestamp);
  }
  return 0;
}

int trackpadSetting(CFStringRef key, CFStringRef domain, int fallback)
{
  int result = fallback;
  CFPropertyListRef value = CFPreferencesCopyAppValue(key, domain);
  if (value == nullptr) {
    return result;
  }
  if (CFGetTypeID(value) == CFNumberGetTypeID()) {
    CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &result);
  } else if (CFGetTypeID(value) == CFBooleanGetTypeID()) {
    result = CFBooleanGetValue(static_cast<CFBooleanRef>(value)) ? 1 : 0;
  }
  CFRelease(value);
  return result;
}

// mirrors System Settings > Trackpad > More Gestures (and three-finger drag in
// Accessibility), so a gesture is only forwarded when macOS would act on it here
TrackpadSwipeRecognizer::Config readTrackpadSettings()
{
  const auto trackpad = CFSTR("com.apple.AppleMultitouchTrackpad");
  // horizontal swipe settings: 0 off, 1 swipe between pages, 2 switch full-screen apps
  constexpr int kOff = 0;
  constexpr int kPages = 1;
  constexpr int kDesktops = 2;
  const bool threeFingerDrag = trackpadSetting(CFSTR("TrackpadThreeFingerDrag"), trackpad, kOff) != kOff;
  const int threeHoriz =
      threeFingerDrag ? kOff : trackpadSetting(CFSTR("TrackpadThreeFingerHorizSwipeGesture"), trackpad, kDesktops);
  const int fourHoriz = trackpadSetting(CFSTR("TrackpadFourFingerHorizSwipeGesture"), trackpad, kDesktops);
  const int threeVert =
      threeFingerDrag ? kOff : trackpadSetting(CFSTR("TrackpadThreeFingerVertSwipeGesture"), trackpad, kDesktops);
  const int fourVert = trackpadSetting(CFSTR("TrackpadFourFingerVertSwipeGesture"), trackpad, kDesktops);

  TrackpadSwipeRecognizer::Config config;
  config.navigateTwoFinger =
      trackpadSetting(CFSTR("AppleEnableSwipeNavigateWithScrolls"), kCFPreferencesAnyApplication, 1) != 0;
  config.navigateThreeFinger = threeHoriz == kPages;
  config.desktopThreeFinger = threeHoriz == kDesktops;
  config.desktopFourFinger = fourHoriz == kDesktops;
  config.overviewThreeFinger = threeVert != kOff;
  config.overviewFourFinger = fourVert != kOff;
  return config;
}

} // namespace

//
// OSXTrackpadGestures
//

OSXTrackpadGestures::OSXTrackpadGestures(Handler handler) : m_handler(std::move(handler))
{
  // do nothing
}

OSXTrackpadGestures::~OSXTrackpadGestures()
{
  stop();
}

void OSXTrackpadGestures::start()
{
  std::lock_guard lock(m_devicesMutex);
  if (m_devices != nullptr) {
    return;
  }

  const auto &api = multitouchApi();
  if (!api.valid()) {
    LOG_WARN("trackpad swipes unavailable: MultitouchSupport framework not found");
    return;
  }

  m_devices = api.createList();
  if (m_devices == nullptr) {
    return;
  }

  const auto config = readTrackpadSettings();
  LOG_DEBUG(
      "trackpad swipes: navigate 2f=%d 3f=%d, desktops 3f=%d 4f=%d, overview 3f=%d 4f=%d", config.navigateTwoFinger,
      config.navigateThreeFinger, config.desktopThreeFinger, config.desktopFourFinger, config.overviewThreeFinger,
      config.overviewFourFinger
  );

  // not listed yet, so no frame callback can read the recognizers while they are built
  const CFIndex count = CFArrayGetCount(m_devices);
  m_recognizers.clear();
  for (CFIndex i = 0; i < count; ++i) {
    m_recognizers.emplace(const_cast<void *>(CFArrayGetValueAtIndex(m_devices, i)), config);
  }
  {
    std::lock_guard lock(g_instancesMutex);
    g_instances.insert(this);
  }
  for (CFIndex i = 0; i < count; ++i) {
    auto device = const_cast<void *>(CFArrayGetValueAtIndex(m_devices, i));
    api.registerCallback(device, contactFrameCallback, this);
    api.startDevice(device, 0);
  }
  LOG_DEBUG("trackpad swipes: watching %ld multitouch device(s)", static_cast<long>(count));
}

void OSXTrackpadGestures::stop()
{
  std::lock_guard lock(m_devicesMutex);
  if (m_devices == nullptr) {
    return;
  }

  const auto &api = multitouchApi();
  const CFIndex count = CFArrayGetCount(m_devices);
  for (CFIndex i = 0; i < count; ++i) {
    auto device = const_cast<void *>(CFArrayGetValueAtIndex(m_devices, i));
    api.unregisterCallback(device, contactFrameCallback);
    api.stopDevice(device);
  }
  {
    // waits for a callback already inside onFrame(); later ones skip this instance
    std::lock_guard lock(g_instancesMutex);
    g_instances.erase(this);
  }
  CFRelease(m_devices);
  m_devices = nullptr;
}

void OSXTrackpadGestures::onFrame(
    void *device, const TrackpadSwipeRecognizer::Contact *contacts, int count, double timestamp
)
{
  // serialized by g_instancesMutex, so the recognizers need no lock of their own
  const auto it = m_recognizers.find(device);
  if (it == m_recognizers.end()) {
    return;
  }
  TrackpadSwipe swipe;
  if (it->second.feed(contacts, count, timestamp, swipe)) {
    m_handler(swipe);
  }
}
