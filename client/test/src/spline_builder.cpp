#include "spline_builder.h"
#include <fstream>
#include <iostream>

SplineBuilder::SplineBuilder(void)
  : m_knot_count(0U), m_is_built(false), m_noise_stddev(0.0)
{

}

SplineBuilder::~SplineBuilder() {

}

SplineBuilder::SplineBuilder(const SplineBuilder &other) {

}


SplineBuilder& SplineBuilder::operator=(const SplineBuilder &other) {
  return *this;
}

bool SplineBuilder::build(const Point *points, const uint32_t count) {
  if (points == nullptr || count < 3 || count > SPLINE_MAX_SAMPLE_SIZE) {
    std::cerr << "Error: Point count must be between 3 and " << SPLINE_MAX_SAMPLE_SIZE << std::endl;
    return false;
  }

  std::vector<double> t_arr(count), x_arr(count), y_arr(count), z_arr(count);

  for (uint32_t i = 0; i < count; ++i) {
    if (i > 0 && points[i].t <= points[i - 1].t) {
      std::cerr << "Error: Parameter 't' must be strictly increasing" << std::endl;
      return false;
    }

    m_knots[i] = points[i];
    
    t_arr[i] = points[i].t;
    x_arr[i] = points[i].x;
    y_arr[i] = points[i].y;
    z_arr[i] = points[i].z;
  }

  m_knot_count = count;
  m_sx.set_points(t_arr, x_arr);
  m_sy.set_points(t_arr, y_arr);
  m_sz.set_points(t_arr, z_arr);
  m_is_built = true;
  
  return true;
}

bool SplineBuilder::build(const double *t_arr, const double *x_arr, const double *y_arr, const double *z_arr, uint32_t count) {  
  if (nullptr == t_arr || nullptr == x_arr || nullptr == y_arr || nullptr == z_arr || count < 3 || count > SPLINE_MAX_SAMPLE_SIZE) {
    std::cerr << "Error: Invalid array pointers or count out of range [3, " << SPLINE_MAX_SAMPLE_SIZE << "]." << std::endl;
    return false;
  }

  Point temp[count];
  
  for (uint32_t i = 0; i < count; ++i) {
    temp[i] = Point{t_arr[i], x_arr[i], y_arr[i], z_arr[i]};
  }

  return build(temp, count);
}

bool SplineBuilder::exportCSV(const std::string &curve_filename, const std::string &m_knotsfilename, int32_t samples) const {
  if (!m_is_built || samples < 2) {
    std::cerr << "Error: Spline is not initialized or sample count is too low." << std::endl;
    return false;
  }

  std::ofstream curve_file(curve_filename);
  
  if (!curve_file.is_open()) {
    std::cerr << "Error: Could not open " << curve_filename << "" << std::endl;
    return false;
  }

  curve_file << "t,x,y,z\n";

  // get start time of spline
  const double t_start = (m_knot_count == 0) ? 0.0 : m_knots[0].t;
  // get end time of spline
  const double t_end = (m_knot_count == 0) ? 0.0 : m_knots[m_knot_count - 1].t;

  for (int i = 0; i <= samples; ++i) {
    double t = t_start + (t_end - t_start) * i / samples;
    Point pt;

    evaluate(t, pt);
    
    curve_file << pt.t << "," << pt.x << "," << pt.y << "," << pt.z << "\n";
  }
  
  curve_file.close();

  std::ofstream m_knotsfile(m_knotsfilename);
  
  if (!m_knotsfile.is_open()) {
    std::cerr << "Error: Could not open " << m_knotsfilename << "" << std::endl;
    return false;
  }

  m_knotsfile << "t,x,y,z\n";
  
  for (uint32_t i = 0; i < m_knot_count; ++i) {
    m_knotsfile << m_knots[i].t << ","
		<< m_knots[i].x << ","
		<< m_knots[i].y << ","
		<< m_knots[i].z << "\n";
  }
  
  m_knotsfile.close();
  
  return true;
}

bool SplineBuilder::evaluate(const double t, Point &point) const {
  if (!m_is_built) {
    return false;
  }

  point.t = t;
  point.x = m_sx(t) + sampleGaussian(m_noise_stddev);
  point.y = m_sy(t) + sampleGaussian(m_noise_stddev);
  point.z = m_sz(t) + sampleGaussian(m_noise_stddev);

  return true;
}

void SplineBuilder::setNoiseStdDev(const double stddev) {
  m_noise_stddev = (stddev > 0.0) ? stddev : 0.0;
  return;
}

void SplineBuilder::info() const {
  std::cout << "X axis info: " << m_sx.info();
  std::cout << "Y axis info: " << m_sx.info();
  std::cout << "Z axis info: " << m_sx.info();
  
  return;
}
