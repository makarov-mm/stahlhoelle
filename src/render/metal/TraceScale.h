#pragma once
#include "platform/Input.h"
#include <algorithm>
#include <cmath>

// Only the trace pass changes resolution. Leave time for presentation and CPU work
// within the 33.3 ms frame budget. Ignore stale samples from the other in-flight frame.
class TraceScale {
  public:
    unsigned update(PixelSize size, unsigned measuredScale, double gpuMs) {
        if (size.width != size_.width || size.height != size_.height) {
            size_ = size;
            const double pixels = double(size.width) * size.height;
            // Start near the existing Quality preset at 1080p and native at 720p.
            const double initial = 67. * std::sqrt(1920. * 1080. / std::max(pixels, 1.));
            scale_ = std::clamp(unsigned(std::round(initial)), 50u, 100u);
            count_ = 0;
            total_ = 0;
            return scale_;
        }
        if (measuredScale != scale_ || !(gpuMs > 0) || !std::isfinite(gpuMs))
            return scale_;

        total_ += std::min(gpuMs, 60.);
        if (++count_ < 8)
            return scale_;
        const double mean = total_ / count_;
        count_ = 0;
        total_ = 0;
        // A dead band prevents small timing fluctuations from reallocating textures.
        // Trace cost tracks pixel count, which grows quadratically with scale.
        if (mean > 30.5 || mean < 26.) {
            const int desired = int(std::round(scale_ * std::sqrt(29. / std::max(mean, 1.))));
            const int current = int(scale_);
            scale_ = std::clamp(desired, std::max(50, current - 10), std::min(100, current + 5));
        }
        return scale_;
    }

  private:
    PixelSize size_{};
    unsigned scale_ = 100, count_ = 0;
    double total_ = 0;
};
