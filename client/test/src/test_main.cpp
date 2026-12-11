#include <iostream>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

#include "spline_builder.h"
#include "coap_client.h"

double clampAx3Range(double val_g) {
  if (val_g > 8.0) { return 8.0; }
  if (val_g < -8.0) { return -8.0; }
  return val_g;
}

struct SharedPlotData {
  std::mutex mtx;
  std::vector<double> t;
  std::vector<double> x;
  std::vector<double> y;
  std::vector<double> z;
  std::atomic<bool> stream_finished{false};
  std::atomic<bool> stop_requested{false};
};

void CoapWorkerThread(SplineBuilder& builder,
                      CoapClient& client,
                      SharedPlotData& shared,
                      double t_start,
                      double dt,
                      int total_intervals) {
  Point point;
  auto next_tick = std::chrono::steady_clock::now();
  const auto period = std::chrono::milliseconds(10); // 100 Hz

  for (int i = 0; i <= total_intervals; ++i) {
    if (shared.stop_requested.load()) {
      break;
    }

    const double t = t_start + dt * static_cast<double>(i);

    if (!builder.evaluate(t, point)) {
      std::cerr << "evaluate failed at t=" << t << std::endl;
      break;
    }

    point.x = clampAx3Range(point.x);
    point.y = clampAx3Range(point.y);
    point.z = clampAx3Range(point.z);

    const uint8_t flags = (i == total_intervals) ? FLAG_END_OF_STREAM : FLAG_NONE;

    if (!client.send(point, flags)) {
      std::cerr << "could not send data to server" << std::endl;
      break;
    }

    {
      std::lock_guard<std::mutex> lock(shared.mtx);
      shared.t.push_back(t);
      shared.x.push_back(point.x);
      shared.y.push_back(point.y);
      shared.z.push_back(point.z);
    }

    if (i < total_intervals) {
      next_tick += period;
      std::this_thread::sleep_until(next_tick);
    }
  }

  client.disconnect();
  shared.stream_finished.store(true);
}

int main(int argc, char **argv) {
  if (3 != argc) {
    std::cerr << "./<app> <spline.txt> <knots.txt>" << std::endl;
    return -1;
  }

  std::srand(static_cast<unsigned int>(std::time(NULL)));

  SplineBuilder builder;
  CoapClient client("example_data", true);

  static const double t_arr[] = {
    0.0,  0.3,  0.6,  0.9,  1.2,  1.5,  1.8,  2.1,  2.4,  2.7,  3.0,
    3.3,  3.6,  3.9,  4.2,  4.5,  4.8,  5.1,  5.4,  5.7,  6.0,  6.3,
    6.6,  6.9,  7.2,  7.5,  7.8,  8.1,  8.4,  8.7,  9.0,  9.3,  9.6
  };

  static const double ax_arr[] = {
    0.15,  0.15,  0.16,  0.15,  0.14,  0.15,  0.15,  0.16,  0.15,  0.42, -0.18,
    0.55, -0.25,  0.62, -0.30,  0.58, -0.28,  0.64, -0.32,  0.60, -0.26,  0.56,
    -0.24,  0.52, -0.20,  0.45, -0.12,  0.30,  0.05,  0.18,  0.15,  0.15,  0.15
  };

  static const double ay_arr[] = {
    -0.25, -0.25, -0.24, -0.25, -0.26, -0.25, -0.25, -0.24, -0.25, -0.10, -0.42,
    -0.05, -0.48,  0.02, -0.52, -0.02, -0.50,  0.04, -0.55,  0.00, -0.48, -0.06,
    -0.45, -0.10, -0.40, -0.15, -0.35, -0.20, -0.28, -0.25, -0.25, -0.25, -0.25
  };

  static const double az_arr[] = {
    0.95,  0.95,  0.95,  0.95,  0.95,  0.95,  0.95,  0.95,  0.95,  1.22,  0.74,
    1.35,  0.68,  1.42,  0.65,  1.38,  0.66,  1.45,  0.64,  1.40,  0.68,  1.36,
    0.70,  1.30,  0.74,  1.20,  0.82,  1.08,  0.92,  0.96,  0.95,  0.95,  0.95
  };

  const uint32_t count = sizeof(t_arr) / sizeof(t_arr[0]);

  builder.setNoiseStdDev(0.01);

  if (!builder.build(t_arr, ax_arr, ay_arr, az_arr, count)) {
    std::cerr << "Spline olusturulamadi." << std::endl;
    return 1;
  }

  const double t_start = t_arr[0];
  const double t_end = t_arr[count - 1];
  const int sample_rate_hz = 100;
  const int total_intervals = static_cast<int>((t_end - t_start) * sample_rate_hz + 0.5);
  const double dt = 1.0 / static_cast<double>(sample_rate_hz);

  if (builder.exportCSV(argv[1], argv[2], total_intervals)) {
    std::cout << "Exported " << argv[1] << " and " << argv[2]
              << " (" << count << " knots, 100 Hz, g units).\n";
  }

  builder.info();

  if (!client.connect("127.0.0.1", 5683)) {
    std::cerr << "could not connect to server" << std::endl;
    return -1;
  }

  if (!glfwInit()) {
    client.disconnect();
    return -1;
  }

  const char* glsl_version = "#version 130";
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

  GLFWwindow* window = glfwCreateWindow(1280, 720, "Axivity AX3 - Canli CoAP & Spline Akisi", nullptr, nullptr);
  if (window == nullptr) {
    glfwTerminate();
    client.disconnect();
    return -1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImPlot::CreateContext();

  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init(glsl_version);

  SharedPlotData shared_data;
  shared_data.t.reserve(total_intervals + 1);
  shared_data.x.reserve(total_intervals + 1);
  shared_data.y.reserve(total_intervals + 1);
  shared_data.z.reserve(total_intervals + 1);

  std::thread worker(CoapWorkerThread,
                     std::ref(builder),
                     std::ref(client),
                     std::ref(shared_data),
                     t_start,
                     dt,
                     total_intervals);

  std::vector<double> local_t, local_x, local_y, local_z;

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();

    {
      std::lock_guard<std::mutex> lock(shared_data.mtx);
      local_t = shared_data.t;
      local_x = shared_data.x;
      local_y = shared_data.y;
      local_z = shared_data.z;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1240, 680), ImGuiCond_FirstUseEver);

    ImGui::Begin("CoAP Telemetry Monitor");

    if (shared_data.stream_finished.load()) {
      ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f),
                         "Durum: Akis Tamamlandi (%zu ornek gonderildi)", local_t.size());
    } else {
      ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                         "Durum: 100 Hz Gonderiliyor... (%zu / %d)", local_t.size(), total_intervals + 1);
    }

    if (ImPlot::BeginPlot("Axivity AX3 Sentetik Ivmeolcer (100 Hz)", ImVec2(-1, -1))) {
      ImPlot::SetupAxes("Zaman (s)", "Ivme (g)");
      ImPlot::SetupAxisLimits(ImAxis_X1, t_start, t_end, ImGuiCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -1.5, 2.0, ImGuiCond_Always);

      if (!local_t.empty()) {
        int n = static_cast<int>(local_t.size());
        ImPlot::PlotLine("Ax (X)", local_t.data(), local_x.data(), n);
        ImPlot::PlotLine("Ay (Y)", local_t.data(), local_y.data(), n);
        ImPlot::PlotLine("Az (Z)", local_t.data(), local_z.data(), n);
      }

      ImPlot::PlotScatter("Knots X", t_arr, ax_arr, count);
      ImPlot::PlotScatter("Knots Y", t_arr, ay_arr, count);
      ImPlot::PlotScatter("Knots Z", t_arr, az_arr, count);

      ImPlot::EndPlot();
    }

    ImGui::End();

    ImGui::Render();
    int display_w, display_h;
    glfwGetFramebufferSize(window, &display_w, &display_h);
    glViewport(0, 0, display_w, display_h);
    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
  }

  shared_data.stop_requested.store(true);
  if (worker.joinable()) {
    worker.join();
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImPlot::DestroyContext();
  ImGui::DestroyContext();

  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
