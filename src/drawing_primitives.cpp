#include "drawing_primitives.h"

#include <math.h>

namespace drawing {
namespace {
constexpr int16_t kScale = 16;
constexpr float kPi = 3.14159265358979323846f;
constexpr int16_t kSampleOffsets[4][2] = {{-4, -4}, {4, -4}, {-4, 4}, {4, 4}};
constexpr uint8_t kMaxCoverage = 4;

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
}

uint16_t scaleColor(uint16_t color, uint8_t amount) {
  const uint8_t red = ((color >> 11) & 0x1F) * 255 / 31;
  const uint8_t green = ((color >> 5) & 0x3F) * 255 / 63;
  const uint8_t blue = (color & 0x1F) * 255 / 31;
  return rgb565((red * amount) / 255, (green * amount) / 255, (blue * amount) / 255);
}

uint16_t coverageColor(uint16_t color, uint8_t coverage) {
  return coverage == kMaxCoverage ? color : scaleColor(color, (coverage * 255) / kMaxCoverage);
}

void drawCoveragePixel(StaticCanvas16& canvas, int16_t x, int16_t y, uint16_t color,
                       uint8_t coverage) {
  if (coverage == 0 || x < 0 || x >= DisplayBuffer::kWidth || y < 0 ||
      y >= DisplayBuffer::kHeight) {
    return;
  }
  canvas.drawPixel(x, y, coverageColor(color, coverage));
}
}  // namespace

void drawAACircle(StaticCanvas16& canvas, int16_t centerX, int16_t centerY, int16_t radius,
                  int16_t halfWidth, uint16_t color) {
  const int16_t outer = radius + halfWidth + 1;
  const int32_t outerQ = static_cast<int32_t>(radius + halfWidth) * kScale;
  const int32_t innerQ = static_cast<int32_t>(max<int16_t>(0, radius - halfWidth)) * kScale;
  const int32_t outerSquared = outerQ * outerQ;
  const int32_t innerSquared = innerQ * innerQ;

  for (int16_t y = centerY - outer; y <= centerY + outer; ++y) {
    if (y < 0 || y >= DisplayBuffer::kHeight) {
      continue;
    }
    for (int16_t x = centerX - outer; x <= centerX + outer; ++x) {
      if (x < 0 || x >= DisplayBuffer::kWidth) {
        continue;
      }

      uint8_t coverage = 0;
      for (const auto& sample : kSampleOffsets) {
        const int32_t dx = (static_cast<int32_t>(x - centerX) * kScale) + sample[0];
        const int32_t dy = (static_cast<int32_t>(y - centerY) * kScale) + sample[1];
        const int32_t distanceSquared = dx * dx + dy * dy;
        if (distanceSquared >= innerSquared && distanceSquared <= outerSquared) {
          ++coverage;
        }
      }

      drawCoveragePixel(canvas, x, y, color, coverage);
    }
  }
}

void drawAALine(StaticCanvas16& canvas, int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                int16_t halfWidth, uint16_t color) {
  const int32_t startX = static_cast<int32_t>(x0) * kScale;
  const int32_t startY = static_cast<int32_t>(y0) * kScale;
  const int32_t endX = static_cast<int32_t>(x1) * kScale;
  const int32_t endY = static_cast<int32_t>(y1) * kScale;
  const int32_t lineX = endX - startX;
  const int32_t lineY = endY - startY;
  const int64_t lengthSquared =
      static_cast<int64_t>(lineX) * lineX + static_cast<int64_t>(lineY) * lineY;

  if (lengthSquared == 0) {
    if (halfWidth <= 0) {
      drawCoveragePixel(canvas, x0, y0, color, kMaxCoverage);
    } else {
      drawAACircle(canvas, x0, y0, halfWidth, halfWidth, color);
    }
    return;
  }

  const int16_t padding = halfWidth + 2;
  const int16_t left = max<int16_t>(0, min<int16_t>(x0, x1) - padding);
  const int16_t right = min<int16_t>(DisplayBuffer::kWidth - 1, max<int16_t>(x0, x1) + padding);
  const int16_t top = max<int16_t>(0, min<int16_t>(y0, y1) - padding);
  const int16_t bottom =
      min<int16_t>(DisplayBuffer::kHeight - 1, max<int16_t>(y0, y1) + padding);
  const int64_t radiusQ = (static_cast<int64_t>(max<int16_t>(0, halfWidth)) * kScale) +
                          (kScale / 2);
  const int64_t radiusSquared = radiusQ * radiusQ;

  for (int16_t y = top; y <= bottom; ++y) {
    for (int16_t x = left; x <= right; ++x) {
      uint8_t coverage = 0;
      for (const auto& sample : kSampleOffsets) {
        const int32_t sampleX = (static_cast<int32_t>(x) * kScale) + sample[0];
        const int32_t sampleY = (static_cast<int32_t>(y) * kScale) + sample[1];
        const int32_t toSampleX = sampleX - startX;
        const int32_t toSampleY = sampleY - startY;
        const int64_t projection =
            static_cast<int64_t>(toSampleX) * lineX + static_cast<int64_t>(toSampleY) * lineY;

        int64_t distanceSquared = 0;
        if (projection <= 0) {
          distanceSquared = static_cast<int64_t>(toSampleX) * toSampleX +
                            static_cast<int64_t>(toSampleY) * toSampleY;
        } else if (projection >= lengthSquared) {
          const int32_t toEndX = sampleX - endX;
          const int32_t toEndY = sampleY - endY;
          distanceSquared = static_cast<int64_t>(toEndX) * toEndX +
                            static_cast<int64_t>(toEndY) * toEndY;
        } else {
          const int64_t cross =
              static_cast<int64_t>(toSampleX) * lineY - static_cast<int64_t>(toSampleY) * lineX;
          distanceSquared = (cross * cross) / lengthSquared;
        }

        if (distanceSquared <= radiusSquared) {
          ++coverage;
        }
      }

      drawCoveragePixel(canvas, x, y, color, coverage);
    }
  }
}

void drawAAArc(StaticCanvas16& canvas, int16_t centerX, int16_t centerY, int16_t radius,
               int16_t halfWidth, int16_t startDeg, int16_t endDeg, uint16_t color) {
  if (endDeg < startDeg) {
    return;
  }

  int16_t previousX = centerX;
  int16_t previousY = centerY;
  bool hasPrevious = false;

  for (int16_t degree = startDeg; degree <= endDeg; ++degree) {
    const float angle = static_cast<float>(degree % 360) * kPi / 180.0f;
    const int16_t x = centerX + static_cast<int16_t>(radius * cosf(angle));
    const int16_t y = centerY + static_cast<int16_t>(radius * sinf(angle));

    if (hasPrevious) {
      drawAALine(canvas, previousX, previousY, x, y, halfWidth, color);
    }

    previousX = x;
    previousY = y;
    hasPrevious = true;
  }
}

}  // namespace drawing
