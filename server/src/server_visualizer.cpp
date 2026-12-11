#include "server_visualizer.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

ServerVisualizer::DualRingBuffer::DualRingBuffer(int capacity)
   : max_size(capacity),
     offset(0),
     count(0),
     t(capacity, 0.0),
     raw_x(capacity, 0.0),
     raw_y(capacity, 0.0),
     raw_z(capacity, 0.0),
     flt_x(capacity, 0.0),
     flt_y(capacity, 0.0),
     flt_z(capacity, 0.0) {}

void ServerVisualizer::DualRingBuffer::add(const Point &raw, const Point &flt) {
   int idx = (count < max_size) ? count++ : offset;
   if (count == max_size && idx == offset) {
      offset = (offset + 1) % max_size;
   }
   t[idx] = raw.t;
   raw_x[idx] = raw.x;
   raw_y[idx] = raw.y;
   raw_z[idx] = raw.z;
   flt_x[idx] = flt.x;
   flt_y[idx] = flt.y;
   flt_z[idx] = flt.z;
}

ServerVisualizer::ServerVisualizer(int width, int height, const std::string &title,
                                   int window_samples, double window_seconds)
   : m_width(width),
     m_height(height),
     m_title(title),
     m_window_samples(window_samples),
     m_window_seconds(window_seconds),
     m_window(nullptr),
     m_initialized(false),
     m_ring(window_samples),
     m_local_ring(window_samples),
     m_cutoff_ui(15.0f),
     m_show_raw(true),
     m_show_filtered(true) {
   m_t.reserve(window_samples);
   m_raw_x.reserve(window_samples);
   m_raw_y.reserve(window_samples);
   m_raw_z.reserve(window_samples);
   m_flt_x.reserve(window_samples);
   m_flt_y.reserve(window_samples);
   m_flt_z.reserve(window_samples);
}

ServerVisualizer::~ServerVisualizer() {
   shutdown();
}

bool ServerVisualizer::init() {
   glfwSetErrorCallback([](int error, const char *description) {
      std::cerr << "GLFW Error (" << error << "): " << description << std::endl;
   });

   if (!glfwInit()) {
      return false;
   }

   const char *glsl_version = "#version 130";
   glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
   glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
   glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);

   m_window = glfwCreateWindow(m_width, m_height, m_title.c_str(), nullptr, nullptr);
   if (m_window == nullptr) {
      glfwTerminate();
      return false;
   }

   glfwMakeContextCurrent(m_window);
   glfwSwapInterval(1);

   IMGUI_CHECKVERSION();
   ImGui::CreateContext();
   ImPlot::CreateContext();

   ImGui::StyleColorsDark();
   ImGui_ImplGlfw_InitForOpenGL(m_window, true);
   ImGui_ImplOpenGL3_Init(glsl_version);

   m_initialized = true;
   return true;
}

void ServerVisualizer::shutdown() {
   if (!m_initialized) {
      return;
   }
   ImGui_ImplOpenGL3_Shutdown();
   ImGui_ImplGlfw_Shutdown();
   ImPlot::DestroyContext();
   ImGui::DestroyContext();
   if (m_window != nullptr) {
      glfwDestroyWindow(m_window);
      m_window = nullptr;
   }
   glfwTerminate();
   m_initialized = false;
}

void ServerVisualizer::pushSample(const Point &raw, const Point &filtered) {
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      m_ring.add(raw, filtered);
   }
   m_eos_received.store(false);
   m_packets_received.fetch_add(1);
}

void ServerVisualizer::notifyEndOfStream() {
   m_eos_received.store(true);
}

bool ServerVisualizer::isFilterEnabled() const {
   return m_filter_enabled.load();
}

bool ServerVisualizer::isStopRequested() const {
   return m_stop_requested.load();
}

double ServerVisualizer::getCutoffHz() const {
   return m_cutoff_hz.load();
}

bool ServerVisualizer::consumeFilterResetRequest() {
   return m_reset_filter.exchange(false);
}

void ServerVisualizer::syncPlotBuffers() {
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      m_local_ring = m_ring;
   }

   m_t.clear();
   m_raw_x.clear();
   m_raw_y.clear();
   m_raw_z.clear();
   m_flt_x.clear();
   m_flt_y.clear();
   m_flt_z.clear();

   for (int i = 0; i < m_local_ring.count; ++i) {
      int idx = (m_local_ring.offset + i) % m_local_ring.max_size;
      m_t.push_back(m_local_ring.t[idx]);
      m_raw_x.push_back(m_local_ring.raw_x[idx]);
      m_raw_y.push_back(m_local_ring.raw_y[idx]);
      m_raw_z.push_back(m_local_ring.raw_z[idx]);
      m_flt_x.push_back(m_local_ring.flt_x[idx]);
      m_flt_y.push_back(m_local_ring.flt_y[idx]);
      m_flt_z.push_back(m_local_ring.flt_z[idx]);
   }
}

void ServerVisualizer::renderFrame() {
   ImGui_ImplOpenGL3_NewFrame();
   ImGui_ImplGlfw_NewFrame();
   ImGui::NewFrame();

   ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
   ImGui::SetNextWindowSize(ImVec2(static_cast<float>(m_width - 20), static_cast<float>(m_height - 20)),
                            ImGuiCond_FirstUseEver);

   ImGui::Begin("CoAP Server - 100 Hz IMU Telemetry & Low-Pass Filter");

   uint64_t rx = m_packets_received.load();
   bool filter_on = m_filter_enabled.load();
   
   ImGui::Text("Packets Received: %llu | Status: %s",
               static_cast<unsigned long long>(rx),
               m_eos_received.load() ? "End of Stream" : "Listening (UDP 5683)");

   if (ImGui::Button(filter_on ? "Disable Filter" : "Enable Filter", ImVec2(140.0f, 0.0f))) {
      bool next_state = !filter_on;
      m_filter_enabled.store(next_state);
      if (next_state) {
         m_reset_filter.store(true); // Re-seed biquad state cleanly on re-enable
      }
   }

   ImGui::SameLine();
   ImGui::TextColored(filter_on ? ImVec4(0.2f, 1.0f, 0.2f, 1.0f) : ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                      "[%s]", filter_on ? "FILTER ACTIVE" : "FILTER BYPASSED");

   if (!filter_on) {
      ImGui::BeginDisabled();
   }
   
   ImGui::SetNextItemWidth(220.0f);
   if (ImGui::SliderFloat("Butterworth Cutoff (Hz)", &m_cutoff_ui, 1.0f, 45.0f, "%.1f Hz")) {
      m_cutoff_hz.store(static_cast<double>(m_cutoff_ui));
   }
   
   ImGui::SameLine();
   if (ImGui::Button("Reset Filter")) {
      m_reset_filter.store(true);
   }

   if (!filter_on) {
      ImGui::EndDisabled();
   }
   
   ImGui::SameLine();
   ImGui::Checkbox("Show Raw", &m_show_raw);
   ImGui::SameLine();
   ImGui::Checkbox("Show Filtered", &m_show_filtered);

   if (ImPlot::BeginPlot("Server IMU Stream (Raw vs. 2nd-Order Butterworth LPF)", ImVec2(-1, -1))) {
      ImPlot::SetupAxes("Time (s)", "Acceleration (g)");

      double current_t = m_t.empty() ? 0.0 : m_t.back();
      double x_max = std::max(m_window_seconds, current_t);
      double x_min = x_max - m_window_seconds;

      ImPlot::SetupAxisLimits(ImAxis_X1, x_min, x_max, ImGuiCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -4.0, 4.0, ImGuiCond_FirstUseEver);

      if (!m_t.empty()) {
         int n = static_cast<int>(m_t.size());
         if (m_show_raw) {
            ImPlot::PlotLine("Raw X", m_t.data(), m_raw_x.data(), n);
            ImPlot::PlotLine("Raw Y", m_t.data(), m_raw_y.data(), n);
            ImPlot::PlotLine("Raw Z", m_t.data(), m_raw_z.data(), n);
         }
         if (m_show_filtered) {
            ImPlot::PlotLine("Filtered X", m_t.data(), m_flt_x.data(), n);
            ImPlot::PlotLine("Filtered Y", m_t.data(), m_flt_y.data(), n);
            ImPlot::PlotLine("Filtered Z", m_t.data(), m_flt_z.data(), n);
         }
      }

      ImPlot::EndPlot();
   }

   ImGui::End();

   ImGui::Render();
   int display_w = 0, display_h = 0;
   glfwGetFramebufferSize(m_window, &display_w, &display_h);
   glViewport(0, 0, display_w, display_h);
   glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
   glClear(GL_COLOR_BUFFER_BIT);
   ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

   glfwSwapBuffers(m_window);
}

void ServerVisualizer::run() {
   if (!m_initialized) {
      return;
   }
   while (!glfwWindowShouldClose(m_window)) {
      glfwPollEvents();
      syncPlotBuffers();
      renderFrame();
   }
   m_stop_requested.store(true);
}
