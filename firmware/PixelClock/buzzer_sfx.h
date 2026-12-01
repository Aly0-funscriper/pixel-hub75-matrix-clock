#pragma once
#include <Arduino.h>
#include <stdint.h>

enum SfxId : uint8_t {
  SFX_NONE = 0,
  SFX_TICK,
  SFX_CONFIRM,
  SFX_BACK,
  SFX_BOOT,
  SFX_SYNC,
  SFX_HOURLY,
};

struct BuzzerPulse {
  uint16_t onMs;
  uint16_t offMs;
};

// Non-blocking rhythmic sound-effects driver for active buzzers (fixed pitch, HIGH/LOW drive).
class ActiveBuzzerSfx {
 public:
  void begin(int pin) {
    pin_ = pin;
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, LOW);
    stop();
  }

  void play(SfxId id, uint32_t nowMs, bool enabled) {
    if (!enabled || id == SFX_NONE || alarmRunning_) return;
    seq_ = sequenceFor(id, len_);
    if (!seq_ || len_ == 0) return;
    idx_ = 0;
    inOn_ = true;
    stepEnd_ = nowMs + seq_[0].onMs;
    setPin(true);
  }

  void stop() {
    seq_ = nullptr;
    len_ = 0;
    idx_ = 0;
    inOn_ = false;
    alarmRunning_ = false;
    setPin(false);
  }

  void tick(uint32_t nowMs, bool alarmActive) {
    if (alarmActive) {
      if (!alarmRunning_) {
        alarmRunning_ = true;
        alarmStart_ = nowMs;
        seq_ = nullptr;
        len_ = 0;
      }
      uint32_t elapsed = nowMs - alarmStart_;
      uint32_t phase = elapsed % 1000;
      bool on = false;
      if (elapsed < 10000) {
        // Stage 1 (0-10s): gentle classic double-beep
        on = (phase < 120) || (phase >= 220 && phase < 340);
      } else if (elapsed < 25000) {
        // Stage 2 (10-25s): brisk triple-beep
        on = (phase < 95) || (phase >= 175 && phase < 270) || (phase >= 350 && phase < 445);
      } else {
        // Stage 3 (>25s): urgent quad-beep
        on = (phase < 80) || (phase >= 150 && phase < 230) ||
             (phase >= 300 && phase < 380) || (phase >= 450 && phase < 530);
      }
      setPin(on);
      return;
    }

    if (alarmRunning_) {
      alarmRunning_ = false;
      setPin(false);
    }

    if (!seq_) return;
    if ((int32_t)(nowMs - stepEnd_) < 0) return;

    if (inOn_) {
      setPin(false);
      if (seq_[idx_].offMs > 0) {
        inOn_ = false;
        stepEnd_ = nowMs + seq_[idx_].offMs;
        return;
      }
      // No trailing gap on this pulse -> advance directly
      idx_++;
    } else {
      idx_++;
    }

    if (idx_ >= len_) {
      seq_ = nullptr;
      len_ = 0;
      setPin(false);
      return;
    }
    inOn_ = true;
    stepEnd_ = nowMs + seq_[idx_].onMs;
    setPin(true);
  }

 private:
  static const BuzzerPulse* sequenceFor(SfxId id, uint8_t& len) {
    static const BuzzerPulse kTick[]    = {{18, 0}};
    static const BuzzerPulse kConfirm[] = {{22, 38}, {36, 0}};
    static const BuzzerPulse kBack[]    = {{42, 0}};
    static const BuzzerPulse kBoot[]    = {{28, 45}, {28, 45}, {70, 0}};
    static const BuzzerPulse kSync[]    = {{25, 45}, {55, 0}};
    static const BuzzerPulse kHourly[]  = {{65, 85}, {65, 0}};
    switch (id) {
      case SFX_TICK:    len = 1; return kTick;
      case SFX_CONFIRM: len = 2; return kConfirm;
      case SFX_BACK:    len = 1; return kBack;
      case SFX_BOOT:    len = 3; return kBoot;
      case SFX_SYNC:    len = 2; return kSync;
      case SFX_HOURLY:  len = 2; return kHourly;
      default:          len = 0; return nullptr;
    }
  }

  void setPin(bool on) {
    if (pin_ < 0 || pinState_ == on) return;
    pinState_ = on;
    digitalWrite(pin_, on ? HIGH : LOW);
  }

  int pin_ = -1;
  bool pinState_ = false;
  bool alarmRunning_ = false;
  uint32_t alarmStart_ = 0;
  const BuzzerPulse* seq_ = nullptr;
  uint8_t len_ = 0;
  uint8_t idx_ = 0;
  bool inOn_ = false;
  uint32_t stepEnd_ = 0;
};
