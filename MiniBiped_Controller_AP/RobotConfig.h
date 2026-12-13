#pragma once
#include "sdkconfig.h"
#if !CONFIG_IDF_TARGET_ESP32S3
#error "Mini Pupper 4 requires ESP32S3 Dev Module."
#endif
#define SERVO_BOARD 2
#define FLIP_PERIOD_MS 2
// Original robot.cc flush() enforces a 5000 us write interval.
#define ORIGINAL_FLIP_PERIOD_MS 5
#define FLIP_FEEDBACK_TIMEOUT_MS 100
#define FLIP_PREPARE_MS 3000
#define FLIP_SETTLE_MS 500
#define FLIP_CURRENT_LIMIT_MA 1500
#define FLIP_MAX_LATE_US 20000

// MiniBiped: right CN6 (3 axes), left CN4 (3 axes).
#define BIPED_AXIS_COUNT 6
#define BIPED_FEEDBACK_MASK 3
#define BIPED_NVS_NAMESPACE "minibiped"
#define INITIAL_SPEED_DEG_S 45.0f
#define WALK_CURRENT_LIMIT_MA 500
