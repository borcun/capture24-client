#pragma once

#include <cstdint>
#define HAVE_SSTREAM
#include "spline.h"

enum Flags {
  FLAG_NONE = 0x00,
  FLAG_END_OF_STREAM = 0x01
};

static uint32_t const SPLINE_MAX_SAMPLE_SIZE = 8192U;
// 4B header + 4 * 8B doubles
static uint8_t const SPLINE_WIRE_SIZE = 36U; 
static uint8_t const SPLINE_PROTOCOL_VERSION = 0x01;
static uint8_t const SPLINE_MAGIC_0 = 0x53;  // 'S'
static uint8_t const SPLINE_MAGIC_1 = 0x4D;  // 'M'

struct Point {
  double t; // time
  double x; // x point
  double y; // y point
  double z; // z point
};

int encode(const Point &point, uint8_t *buf, const uint8_t flags);
bool decode(const uint8_t *payload, const uint8_t length, Point &point, uint8_t &flags);
