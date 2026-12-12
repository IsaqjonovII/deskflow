/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <CoreFoundation/CoreFoundation.h>

#include <functional>
#include <map>
#include <mutex>

//! Trackpad swipes recognized from raw finger contacts
enum class TrackpadSwipe
{
  Back,            //!< two-finger flick right
  Forward,         //!< two-finger flick left
  DesktopNext,     //!< three/four-finger swipe left
  DesktopPrevious, //!< three/four-finger swipe right
  Overview         //!< three/four-finger swipe up
};

//! Recognizes swipes from trackpad contact frames
/*!
Positions are normalized to the trackpad (0..1, y grows upwards). Fires at
most once per gesture; a gesture ends when fewer than two fingers touch.
*/
class TrackpadSwipeRecognizer
{
public:
  struct Contact
  {
    float x;
    float y;
  };

  //! Which swipes to recognize, mirroring the macOS trackpad settings
  struct Config
  {
    bool navigateTwoFinger = true;    //!< swipe between pages: two fingers
    bool navigateThreeFinger = false; //!< swipe between pages: three fingers
    bool desktopThreeFinger = true;   //!< swipe between full-screen apps: three fingers
    bool desktopFourFinger = true;    //!< swipe between full-screen apps: four fingers
    bool overviewThreeFinger = true;  //!< Mission Control: three fingers
    bool overviewFourFinger = true;   //!< Mission Control: four fingers
  };

  TrackpadSwipeRecognizer();
  explicit TrackpadSwipeRecognizer(const Config &config);

  //! Feeds one frame of touching contacts; returns true and sets \p swipe when one is recognized
  bool feed(const Contact *contacts, int count, double timestamp, TrackpadSwipe &swipe);

  // three/four-finger swipe: fires mid-gesture after this much travel
  static constexpr double kDesktopDistance = 0.07;
  // two-finger back/forward: judged when the fingers lift. a short, quick, mostly
  // horizontal flick (measured: 0.06-0.18 travel in 0.09-0.2 s); longer contacts,
  // such as horizontal scrolling or panning a canvas, never navigate
  static constexpr double kNavigateDistance = 0.05;
  static constexpr double kNavigateMaxSeconds = 0.35;
  static constexpr double kNavigateMinSpeed = 0.25; // per second

private:
  bool isNavigateFlick(TrackpadSwipe &swipe) const;

  Config m_config;
  bool m_tracking = false;
  bool m_fired = false; // until all but one finger lift
  int m_fingers = 0;
  double m_startX = 0.0;
  double m_startY = 0.0;
  double m_startTime = 0.0;
  double m_lastX = 0.0;
  double m_lastY = 0.0;
  double m_lastTime = 0.0;
  // distance between two fingers: a swipe keeps it, a pinch or a resting thumb does not
  double m_startSpread = 0.0;
  double m_lastSpread = 0.0;
};

//! Reads trackpad contacts via the private MultitouchSupport framework
/*!
The event tap only sees anonymous gesture events for multi-finger swipes, with
no finger count or direction, so swipes are recognized from raw contacts. The
framework is loaded at runtime; if it is missing, start() logs and does nothing.
start() reads the macOS trackpad settings, so only gestures enabled there are
recognized. The handler is called on a MultitouchSupport thread.
*/
class OSXTrackpadGestures
{
public:
  using Handler = std::function<void(TrackpadSwipe)>;

  explicit OSXTrackpadGestures(Handler handler);
  ~OSXTrackpadGestures();

  OSXTrackpadGestures(const OSXTrackpadGestures &) = delete;
  OSXTrackpadGestures &operator=(const OSXTrackpadGestures &) = delete;

  void start();
  //! After this returns no frame callback is running or will run for this object
  void stop();

  //! Called by the framework for each contact frame, under the instance registry lock
  void onFrame(void *device, const TrackpadSwipeRecognizer::Contact *contacts, int count, double timestamp);

private:
  Handler m_handler;
  // guards m_devices (start/stop); never held while frames are delivered
  std::mutex m_devicesMutex;
  CFMutableArrayRef m_devices = nullptr;
  // one per device, so frames from several trackpads/mice do not mix.
  // written in start() before callbacks are registered, read only by onFrame()
  std::map<void *, TrackpadSwipeRecognizer> m_recognizers;
};
