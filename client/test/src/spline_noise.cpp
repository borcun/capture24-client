#include <cmath>
#include "spline_noise.h"

double sampleGaussian(double stddev) {
  if (stddev <= 0.0) {
    return 0.0;
  }

  // Uniform random numbers in (0, 1]
  double u1 = (static_cast<double>(rand()) + 1.0) / (static_cast<double>(RAND_MAX) + 1.0);
  double u2 = (static_cast<double>(rand()) + 1.0) / (static_cast<double>(RAND_MAX) + 1.0);
  double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);

  return z0 * stddev;
}
