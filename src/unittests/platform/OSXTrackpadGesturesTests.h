/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXTrackpadGestures.h"

#include <QTest>

#include <optional>

class OSXTrackpadGesturesTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void threeFingerLeft_nextDesktop();
  void fourFingerRight_previousDesktop();
  void threeFingerUp_overview();
  void threeFingerDiagonal_nothing();
  void twoFingerFlickRight_back();
  void twoFingerFlickLeft_forward();
  void twoFingerSlowHorizontalScroll_nothing();
  void twoFingerMeasuredFlicks_navigate();
  void twoFingerQuickVerticalScroll_nothing();
  void twoFingerTap_nothing();
  void pinchSideways_nothing();
  void restingThumbAndMovingFinger_nothing();
  void settingsOff_nothing();
  void threeFingerPagesSetting_navigates();
  void firesOncePerGesture();
  void fingersLanding_thenSwipe();
  void nextGestureFiresAgain();

private:
  // moves `fingers` contacts from (x0,y0) to (x1,y1) over `seconds` in `steps` frames;
  // returns the first swipe recognized
  std::optional<TrackpadSwipe> drag(
      TrackpadSwipeRecognizer &r, int fingers, float x0, float y0, float x1, float y1, double seconds, int steps = 10,
      double start = 0.0
  );
  // two fingers moving independently: a from a0 to a1, b from b0 to b1 (x only)
  std::optional<TrackpadSwipe> dragApart(
      TrackpadSwipeRecognizer &r, float a0, float a1, float b0, float b1, double seconds, int steps = 10
  );
  // all fingers up; returns the swipe recognized on release, if any
  std::optional<TrackpadSwipe> lift(TrackpadSwipeRecognizer &r, double time);
};
