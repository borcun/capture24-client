#pragma once

// Box-Muller transform: generates zero-mean Gaussian noise with standard deviation `stddev`
double sampleGaussian(const double stddev);
