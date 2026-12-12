/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "OSXTrackpadGesturesTests.h"

#include <vector>

using Contact = TrackpadSwipeRecognizer::Contact;

std::optional<TrackpadSwipe> OSXTrackpadGesturesTests::drag(
    TrackpadSwipeRecognizer &r, int fingers, float x0, float y0, float x1, float y1, double seconds, int steps,
    double start
)
{
  std::optional<TrackpadSwipe> first;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    std::vector<Contact> contacts;
    for (int f = 0; f < fingers; ++f) {
      // fingers side by side, 0.05 apart, moving together
      contacts.push_back({x0 + (x1 - x0) * t + 0.05f * f, y0 + (y1 - y0) * t});
    }
    TrackpadSwipe swipe;
    if (r.feed(contacts.data(), fingers, start + seconds * t, swipe) && !first) {
      first = swipe;
    }
  }
  return first;
}

std::optional<TrackpadSwipe> OSXTrackpadGesturesTests::dragApart(
    TrackpadSwipeRecognizer &r, float a0, float a1, float b0, float b1, double seconds, int steps
)
{
  std::optional<TrackpadSwipe> first;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const Contact contacts[] = {{a0 + (a1 - a0) * t, 0.5f}, {b0 + (b1 - b0) * t, 0.5f}};
    TrackpadSwipe swipe;
    if (r.feed(contacts, 2, seconds * t, swipe) && !first) {
      first = swipe;
    }
  }
  return first;
}

std::optional<TrackpadSwipe> OSXTrackpadGesturesTests::lift(TrackpadSwipeRecognizer &r, double time)
{
  TrackpadSwipe swipe;
  if (r.feed(nullptr, 0, time, swipe)) {
    return swipe;
  }
  return std::nullopt;
}

void OSXTrackpadGesturesTests::threeFingerLeft_nextDesktop()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(drag(r, 3, 0.6f, 0.5f, 0.3f, 0.52f, 0.4) == TrackpadSwipe::DesktopNext);
}

void OSXTrackpadGesturesTests::fourFingerRight_previousDesktop()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(drag(r, 4, 0.3f, 0.5f, 0.6f, 0.5f, 1.0) == TrackpadSwipe::DesktopPrevious);
}

void OSXTrackpadGesturesTests::threeFingerUp_overview()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(drag(r, 3, 0.5f, 0.3f, 0.5f, 0.6f, 0.4) == TrackpadSwipe::Overview);
}

void OSXTrackpadGesturesTests::threeFingerDiagonal_nothing()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 3, 0.3f, 0.3f, 0.5f, 0.5f, 0.4));
  QVERIFY(!lift(r, 0.5));
}

void OSXTrackpadGesturesTests::twoFingerFlickRight_back()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.3f, 0.5f, 0.45f, 0.5f, 0.15));
  QVERIFY(lift(r, 0.16) == TrackpadSwipe::Back);
}

void OSXTrackpadGesturesTests::twoFingerFlickLeft_forward()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.7f, 0.5f, 0.55f, 0.51f, 0.12));
  QVERIFY(lift(r, 0.13) == TrackpadSwipe::Forward);
}

void OSXTrackpadGesturesTests::twoFingerSlowHorizontalScroll_nothing()
{
  // panning a canvas sideways: long contact
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.2f, 0.5f, 0.5f, 0.5f, 1.5, 30));
  QVERIFY(!lift(r, 1.6));
}

void OSXTrackpadGesturesTests::twoFingerMeasuredFlicks_navigate()
{
  // real flicks logged on a MacBook trackpad: dx, dy, seconds
  struct Flick
  {
    float dx;
    float dy;
    double seconds;
    TrackpadSwipe expected;
  };
  const Flick flicks[] = {
      {0.175f, 0.016f, 0.144, TrackpadSwipe::Back},
      {-0.128f, -0.008f, 0.088, TrackpadSwipe::Forward},
      {0.108f, 0.010f, 0.104, TrackpadSwipe::Back},
      {-0.072f, 0.025f, 0.200, TrackpadSwipe::Forward},
      {-0.060f, 0.020f, 0.192, TrackpadSwipe::Forward},
  };
  for (const auto &f : flicks) {
    TrackpadSwipeRecognizer r;
    QVERIFY(!drag(r, 2, 0.5f, 0.5f, 0.5f + f.dx, 0.5f + f.dy, f.seconds));
    QVERIFY(lift(r, f.seconds + 0.01) == f.expected);
  }
  // logged slow sideways scroll: same distance, too long
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.5f, 0.5f, 0.441f, 0.551f, 0.44));
  QVERIFY(!lift(r, 0.45));
}

void OSXTrackpadGesturesTests::twoFingerQuickVerticalScroll_nothing()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.5f, 0.5f, 0.502f, 0.577f, 0.216));
  QVERIFY(!lift(r, 0.22));
}

void OSXTrackpadGesturesTests::twoFingerTap_nothing()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.5f, 0.5f, 0.503f, 0.511f, 0.164));
  QVERIFY(!lift(r, 0.17));
}

void OSXTrackpadGesturesTests::pinchSideways_nothing()
{
  // fingers spread horizontally, slightly off-centre: the centroid moves 0.06 quickly
  TrackpadSwipeRecognizer r;
  QVERIFY(!dragApart(r, 0.45f, 0.40f, 0.55f, 0.72f, 0.2));
  QVERIFY(!lift(r, 0.21));
}

void OSXTrackpadGesturesTests::restingThumbAndMovingFinger_nothing()
{
  // thumb rests at 0.3 while a finger flicks 0.12 sideways
  TrackpadSwipeRecognizer r;
  QVERIFY(!dragApart(r, 0.3f, 0.3f, 0.5f, 0.62f, 0.15));
  QVERIFY(!lift(r, 0.16));
}

void OSXTrackpadGesturesTests::settingsOff_nothing()
{
  // swipe between pages off, three-finger drag on, four-finger gestures off
  TrackpadSwipeRecognizer::Config config;
  config.navigateTwoFinger = false;
  config.desktopThreeFinger = false;
  config.overviewThreeFinger = false;
  config.desktopFourFinger = false;
  config.overviewFourFinger = false;

  TrackpadSwipeRecognizer r(config);
  QVERIFY(!drag(r, 2, 0.3f, 0.5f, 0.45f, 0.5f, 0.15));
  QVERIFY(!lift(r, 0.16));
  QVERIFY(!drag(r, 3, 0.6f, 0.5f, 0.3f, 0.5f, 0.4, 10, 1.0));
  QVERIFY(!lift(r, 1.5));
  QVERIFY(!drag(r, 4, 0.5f, 0.3f, 0.5f, 0.6f, 0.4, 10, 2.0));
  QVERIFY(!lift(r, 2.5));
}

void OSXTrackpadGesturesTests::threeFingerPagesSetting_navigates()
{
  // "swipe between pages: three fingers" with full-screen apps on four fingers
  TrackpadSwipeRecognizer::Config config;
  config.navigateThreeFinger = true;
  config.desktopThreeFinger = false;

  TrackpadSwipeRecognizer r(config);
  QVERIFY(drag(r, 3, 0.3f, 0.5f, 0.5f, 0.5f, 0.3) == TrackpadSwipe::Back);
  QVERIFY(!lift(r, 0.4));
  QVERIFY(drag(r, 4, 0.6f, 0.5f, 0.3f, 0.5f, 0.3, 10, 0.5) == TrackpadSwipe::DesktopNext);
}

void OSXTrackpadGesturesTests::firesOncePerGesture()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(drag(r, 3, 0.8f, 0.5f, 0.6f, 0.5f, 0.3) == TrackpadSwipe::DesktopNext);
  // keep moving in the same gesture: no second switch
  QVERIFY(!drag(r, 3, 0.6f, 0.5f, 0.1f, 0.5f, 0.5, 10, 0.3));
  // lifting to two fingers and flicking must not navigate either
  QVERIFY(!drag(r, 2, 0.1f, 0.5f, 0.3f, 0.5f, 0.1, 10, 0.8));
  QVERIFY(!lift(r, 0.95));
}

void OSXTrackpadGesturesTests::fingersLanding_thenSwipe()
{
  // two fingers rest briefly, then a third lands and swipes
  TrackpadSwipeRecognizer r;
  QVERIFY(!drag(r, 2, 0.5f, 0.5f, 0.5f, 0.5f, 0.5));
  QVERIFY(drag(r, 3, 0.5f, 0.5f, 0.2f, 0.5f, 0.3, 10, 0.5) == TrackpadSwipe::DesktopNext);
}

void OSXTrackpadGesturesTests::nextGestureFiresAgain()
{
  TrackpadSwipeRecognizer r;
  QVERIFY(drag(r, 3, 0.8f, 0.5f, 0.4f, 0.5f, 0.3) == TrackpadSwipe::DesktopNext);
  QVERIFY(!lift(r, 0.4));
  QVERIFY(drag(r, 3, 0.4f, 0.5f, 0.8f, 0.5f, 0.3, 10, 0.5) == TrackpadSwipe::DesktopPrevious);
}

QTEST_MAIN(OSXTrackpadGesturesTests)
