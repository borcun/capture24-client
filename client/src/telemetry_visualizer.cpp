#include "telemetry_visualizer.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

namespace {
   constexpr long kBytesPerMinute = 300000L;

   bool hasCsvExtension(const std::string &filename) {
      if (filename.size() < 4) {
         return false;
      }
      std::string ext = filename.substr(filename.size() - 4);
      return (ext == ".csv" || ext == ".CSV");
   }

   std::string parentDirectory(const std::string &path) {
      if (path.empty() || path == "/") {
         return "/";
      }
      std::string clean = path;
      while (clean.size() > 1 && clean.back() == '/') {
         clean.pop_back();
      }
      size_t pos = clean.find_last_of('/');
      if (pos == std::string::npos || pos == 0) {
         return "/";
      }
      return clean.substr(0, pos);
   }

   ImVec4 annotationColor(const std::string &ann) {
      if (ann.empty() || ann == "NA") {
         return ImVec4(0.65f, 0.65f, 0.65f, 1.0f); // Gray: unannotated
      }
      if (ann.find("sleep") != std::string::npos) {
         return ImVec4(0.45f, 0.70f, 1.0f, 1.0f);  // Blue: sleep
      }
      if (ann.find("sitting") != std::string::npos || ann.find("sedentary") != std::string::npos) {
         return ImVec4(1.0f, 0.85f, 0.30f, 1.0f);  // Amber: sedentary
      }
      if (ann.find("walk") != std::string::npos || ann.find("bicycling") != std::string::npos ||
          ann.find("moderate") != std::string::npos || ann.find("vigorous") != std::string::npos) {
         return ImVec4(0.25f, 1.0f, 0.45f, 1.0f);  // Green: active movement
      }
      return ImVec4(0.95f, 0.95f, 0.95f, 1.0f);   // White: other labeled activity
   }
} // namespace

TelemetryVisualizer::ScrollingRingBuffer::ScrollingRingBuffer(int capacity)
   : max_size(capacity),
     offset(0),
     count(0),
     t(capacity, 0.0),
     x(capacity, 0.0),
     y(capacity, 0.0),
     z(capacity, 0.0) {}

void TelemetryVisualizer::ScrollingRingBuffer::addPoint(double timestamp, double ax, double ay, double az) {
   if (count < max_size) {
      t[count] = timestamp;
      x[count] = ax;
      y[count] = ay;
      z[count] = az;
      ++count;
   } else {
      t[offset] = timestamp;
      x[offset] = ax;
      y[offset] = ay;
      z[offset] = az;
      offset = (offset + 1) % max_size;
   }
}

void TelemetryVisualizer::ScrollingRingBuffer::clear() {
   offset = 0;
   count = 0;
}

TelemetryVisualizer::TelemetryVisualizer(int width, int height, const std::string &title,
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
     m_port_input(5683),
     m_active_endpoint{"127.0.0.1", 5683, "example_data"},
     m_has_pending_file(false),
     m_open_browser_popup(false),
     m_selected_entry_idx(-1) {
   std::snprintf(m_ip_buf, sizeof(m_ip_buf), "127.0.0.1");
   std::snprintf(m_resource_buf, sizeof(m_resource_buf), "example_data");

   m_plot_t.reserve(window_samples);
   m_plot_x.reserve(window_samples);
   m_plot_y.reserve(window_samples);
   m_plot_z.reserve(window_samples);

   char cwd[1024];
   if (getcwd(cwd, sizeof(cwd)) != nullptr) {
      m_current_dir = cwd;
   } else {
      m_current_dir = "/";
   }
}

TelemetryVisualizer::~TelemetryVisualizer() {
   shutdown();
}

bool TelemetryVisualizer::init() {
   glfwSetErrorCallback([](int error, const char *description) {
      std::cerr << "GLFW Error (" << error << "): " << description << std::endl;
   });

   if (!glfwInit()) {
      std::cerr << "glfwInit() failed! Check DISPLAY="
                << (std::getenv("DISPLAY") ? std::getenv("DISPLAY") : "NULL") << std::endl;
      return false;
   }

   const char *glsl_version = "#version 130";
   glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
   glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
   glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
   glfwWindowHint(GLFW_FOCUSED, GLFW_TRUE);

   m_window = glfwCreateWindow(m_width, m_height, m_title.c_str(), nullptr, nullptr);
   if (m_window == nullptr) {
      std::cerr << "glfwCreateWindow() failed!" << std::endl;
      glfwTerminate();
      return false;
   }

   glfwShowWindow(m_window);
   glfwFocusWindow(m_window);
   glfwMakeContextCurrent(m_window);
   glfwSwapInterval(1);

   IMGUI_CHECKVERSION();
   ImGui::CreateContext();
   ImPlot::CreateContext();

   ImGui::StyleColorsDark();
   ImGui_ImplGlfw_InitForOpenGL(m_window, true);
   ImGui_ImplOpenGL3_Init(glsl_version);

   refreshDirectory(m_current_dir);
   m_initialized = true;
   return true;
}

void TelemetryVisualizer::shutdown() {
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

void TelemetryVisualizer::pushSample(double t, double x, double y, double z, const std::string &annotation) {
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      m_ring.addPoint(t, x, y, z);
      m_current_annotation = annotation;
   }
   
   m_samples_sent.fetch_add(1);
}

void TelemetryVisualizer::resetSamples() {
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      m_ring.clear();
      m_current_annotation.clear();
   }
   
   m_samples_sent.store(0);
   m_stream_finished.store(false);
   m_seek_bytes_requested.store(0);
}

void TelemetryVisualizer::setStreamFinished(bool finished) {
   m_stream_finished.store(finished);
}

void TelemetryVisualizer::setConnected(bool connected, const std::string &error_msg) {
   m_connected.store(connected);
   if (!connected) {
      m_connect_requested.store(false);
   }
   std::lock_guard<std::mutex> lock(m_mtx);
   m_conn_error = error_msg;
}

void TelemetryVisualizer::setActiveFile(const std::string &filepath) {
   std::lock_guard<std::mutex> lock(m_mtx);
   m_active_file = filepath;
}

void TelemetryVisualizer::requestOpenFile(const std::string &filepath) {
   std::lock_guard<std::mutex> lock(m_mtx);
   m_pending_file = filepath;
   m_has_pending_file = true;
}

bool TelemetryVisualizer::isStopRequested() const {
   return m_stop_requested.load();
}

bool TelemetryVisualizer::isPaused() const {
   return m_paused.load();
}

bool TelemetryVisualizer::isConnectRequested() const {
   return m_connect_requested.load();
}

EndpointConfig TelemetryVisualizer::getEndpointConfig() const {
   std::lock_guard<std::mutex> lock(m_mtx);
   return m_active_endpoint;
}

long TelemetryVisualizer::consumeSeekBytesRequest() {
   return m_seek_bytes_requested.exchange(0);
}

bool TelemetryVisualizer::consumeSelectedFile(std::string &out_path) {
   std::lock_guard<std::mutex> lock(m_mtx);
   if (!m_has_pending_file) {
      return false;
   }
   out_path = m_pending_file;
   m_has_pending_file = false;
   return true;
}

void TelemetryVisualizer::refreshDirectory(const std::string &dir_path) {
   DIR *dir = opendir(dir_path.c_str());
   if (dir == nullptr) {
      return;
   }

   std::vector<DirEntry> dirs;
   std::vector<DirEntry> files;

   struct dirent *ent = nullptr;
   while ((ent = readdir(dir)) != nullptr) {
      if (std::strcmp(ent->d_name, ".") == 0 || std::strcmp(ent->d_name, "..") == 0) {
         continue;
      }

      std::string full_path = (dir_path == "/")
         ? ("/" + std::string(ent->d_name))
         : (dir_path + "/" + ent->d_name);

      struct stat st {};
      if (stat(full_path.c_str(), &st) != 0) {
         continue;
      }

      if (S_ISDIR(st.st_mode)) {
         dirs.push_back({ent->d_name, true, 0});
      } else if (S_ISREG(st.st_mode) && hasCsvExtension(ent->d_name)) {
         files.push_back({ent->d_name, false, static_cast<uintmax_t>(st.st_size)});
      }
   }
   closedir(dir);

   auto alphaSort = [](const DirEntry &a, const DirEntry &b) {
      return a.name < b.name;
   };
   std::sort(dirs.begin(), dirs.end(), alphaSort);
   std::sort(files.begin(), files.end(), alphaSort);

   m_current_dir = dir_path;
   m_dir_entries.clear();
   m_dir_entries.insert(m_dir_entries.end(), dirs.begin(), dirs.end());
   m_dir_entries.insert(m_dir_entries.end(), files.begin(), files.end());
   m_selected_entry_idx = -1;
}

void TelemetryVisualizer::renderEndpointBar() {
   bool conn_req = m_connect_requested.load();
   bool is_conn = m_connected.load();

   // Lock endpoint fields while connected so IP/Port/Resource cannot change mid-stream
   if (conn_req) {
      ImGui::BeginDisabled();
   }

   ImGui::SetNextItemWidth(150.0f);
   ImGui::InputText("IP", m_ip_buf, sizeof(m_ip_buf));
   ImGui::SameLine();

   ImGui::SetNextItemWidth(90.0f);
   if (ImGui::InputInt("Port", &m_port_input, 0, 0)) {
      m_port_input = std::max(1, std::min(65535, m_port_input));
   }
   ImGui::SameLine();

   ImGui::SetNextItemWidth(180.0f);
   ImGui::InputText("Resource", m_resource_buf, sizeof(m_resource_buf));

   if (conn_req) {
      ImGui::EndDisabled();
   }

   ImGui::SameLine();
   if (!conn_req) {
      if (ImGui::Button("Connect")) {
         std::string res = m_resource_buf;
         if (!res.empty() && res.front() == '/') {
            res.erase(0, 1); // Strip leading '/' for libcoap URI path
         }
         {
            std::lock_guard<std::mutex> lock(m_mtx);
            m_active_endpoint.ip = m_ip_buf;
            m_active_endpoint.port = m_port_input;
            m_active_endpoint.resource = res;
            m_conn_error.clear();
         }
         m_connect_requested.store(true);
      }
   } else {
      if (ImGui::Button("Disconnect")) {
         m_connect_requested.store(false);
      }
   }

   ImGui::SameLine();
   std::string err;
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      err = m_conn_error;
   }

   if (is_conn) {
      ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "Connected (coap://%s:%d/%s)",
                         m_ip_buf, m_port_input, m_resource_buf);
   } else if (!err.empty()) {
      ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Error: %s", err.c_str());
   } else {
      ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "Disconnected");
   }
}

void TelemetryVisualizer::renderFileBrowserModal() {
   if (m_open_browser_popup) {
      ImGui::OpenPopup("Select CAPTURE-24 CSV");
      m_open_browser_popup = false;
   }

   ImGui::SetNextWindowSize(ImVec2(720, 460), ImGuiCond_FirstUseEver);
   if (ImGui::BeginPopupModal("Select CAPTURE-24 CSV", nullptr, ImGuiWindowFlags_None)) {
      if (ImGui::Button("Up (..)")) {
         refreshDirectory(parentDirectory(m_current_dir));
      }
      ImGui::SameLine();
      ImGui::TextWrapped("Path: %s", m_current_dir.c_str());
      ImGui::Separator();

      ImGui::BeginChild("FileListRegion", ImVec2(0, -36), true);
      for (int i = 0; i < static_cast<int>(m_dir_entries.size()); ++i) {
         const DirEntry &entry = m_dir_entries[i];
         char label[512];
         if (entry.is_dir) {
            std::snprintf(label, sizeof(label), "[DIR]  %s", entry.name.c_str());
         } else {
            double size_mb = static_cast<double>(entry.size_bytes) / (1024.0 * 1024.0);
            std::snprintf(label, sizeof(label), "[CSV]  %s  (%.1f MB)", entry.name.c_str(), size_mb);
         }

         bool is_selected = (m_selected_entry_idx == i);
         if (ImGui::Selectable(label, is_selected, ImGuiSelectableFlags_AllowDoubleClick)) {
            m_selected_entry_idx = i;
            if (ImGui::IsMouseDoubleClicked(0)) {
               std::string next_path = (m_current_dir == "/")
                  ? ("/" + entry.name)
                  : (m_current_dir + "/" + entry.name);
               if (entry.is_dir) {
                  refreshDirectory(next_path);
                  break;
               } else {
                  requestOpenFile(next_path);
                  ImGui::CloseCurrentPopup();
                  break;
               }
            }
         }
      }
      ImGui::EndChild();

      bool can_open = (m_selected_entry_idx >= 0 &&
                       m_selected_entry_idx < static_cast<int>(m_dir_entries.size()) &&
                       !m_dir_entries[m_selected_entry_idx].is_dir);

      if (!can_open) {
         ImGui::BeginDisabled();
      }
      if (ImGui::Button("Open Selected", ImVec2(130, 0))) {
         const DirEntry &entry = m_dir_entries[m_selected_entry_idx];
         std::string chosen = (m_current_dir == "/")
            ? ("/" + entry.name)
            : (m_current_dir + "/" + entry.name);
         requestOpenFile(chosen);
         ImGui::CloseCurrentPopup();
      }
      if (!can_open) {
         ImGui::EndDisabled();
      }

      ImGui::SameLine();
      if (ImGui::Button("Cancel", ImVec2(100, 0))) {
         ImGui::CloseCurrentPopup();
      }

      ImGui::EndPopup();
   }
}

void TelemetryVisualizer::renderStatusBanner() {
   std::string annotation;
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      annotation = m_current_annotation;
   }

   const char *display_label = (annotation.empty() || annotation == "NA")
      ? "No Annotation (NA)"
      : annotation.c_str();

   ImGui::Text("Person Activity Status:");
   ImGui::SameLine();
   ImGui::SetWindowFontScale(1.25f);
   ImGui::TextColored(annotationColor(annotation), "[ %s ]", display_label);
   ImGui::SetWindowFontScale(1.0f);
}

void TelemetryVisualizer::syncPlotBuffers() {
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      m_local_ring = m_ring;
   }

   m_plot_t.clear();
   m_plot_x.clear();
   m_plot_y.clear();
   m_plot_z.clear();

   for (int i = 0; i < m_local_ring.count; ++i) {
      int idx = (m_local_ring.offset + i) % m_local_ring.max_size;
      m_plot_t.push_back(m_local_ring.t[idx]);
      m_plot_x.push_back(m_local_ring.x[idx]);
      m_plot_y.push_back(m_local_ring.y[idx]);
      m_plot_z.push_back(m_local_ring.z[idx]);
   }
}

void TelemetryVisualizer::renderFrame() {
   ImGui_ImplOpenGL3_NewFrame();
   ImGui_ImplGlfw_NewFrame();
   ImGui::NewFrame();

   ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
   ImGui::SetNextWindowSize(ImVec2(static_cast<float>(m_width - 20), static_cast<float>(m_height - 20)),
                            ImGuiCond_FirstUseEver);

   ImGui::Begin("CAPTURE-24 CoAP Telemetry");

   renderEndpointBar();
   ImGui::Separator();

   if (ImGui::Button("Open CSV...")) {
      refreshDirectory(m_current_dir);
      m_open_browser_popup = true;
   }
   ImGui::SameLine();

   std::string current_file;
   {
      std::lock_guard<std::mutex> lock(m_mtx);
      current_file = m_active_file;
   }

   uint64_t sent = m_samples_sent.load();
   double elapsed_sec = static_cast<double>(sent) * 0.01;

   if (current_file.empty()) {
      ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "No CSV selected. Click 'Open CSV...' to browse.");
   } else if (m_stream_finished.load()) {
      ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f),
                         "Finished [%s] | Total: %llu (%.2f s)",
                         current_file.c_str(), static_cast<unsigned long long>(sent), elapsed_sec);
   } else {
      bool paused = m_paused.load();
      if (ImGui::Button(paused ? "Resume" : "Pause")) {
         m_paused.store(!paused);
      }
      ImGui::SameLine();
      if (ImGui::Button("Seek +5 min (~1.5 MB)")) {
         m_seek_bytes_requested.fetch_add(5L * kBytesPerMinute);
      }
      ImGui::SameLine();
      if (ImGui::Button("Seek +30 min (~9 MB)")) {
         m_seek_bytes_requested.fetch_add(30L * kBytesPerMinute);
      }
      ImGui::SameLine();
      ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                         "%s [%s] | Sent: %llu (%.2f s)",
                         paused ? "Paused" : "Streaming",
                         current_file.c_str(),
                         static_cast<unsigned long long>(sent),
                         elapsed_sec);
   }

   renderFileBrowserModal();
   ImGui::Separator();
   renderStatusBanner();

   if (ImPlot::BeginPlot("CAPTURE-24 3-Axis Accelerometer (10s Sliding Window)", ImVec2(-1, -1))) {
      ImPlot::SetupAxes("Time (s)", "Acceleration (g)");

      double current_t = m_plot_t.empty() ? 0.0 : m_plot_t.back();
      double x_max = std::max(m_window_seconds, current_t);
      double x_min = x_max - m_window_seconds;

      ImPlot::SetupAxisLimits(ImAxis_X1, x_min, x_max, ImGuiCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -4.0, 4.0, ImGuiCond_FirstUseEver);

      if (!m_plot_t.empty()) {
         int n = static_cast<int>(m_plot_t.size());
         ImPlot::PlotLine("X", m_plot_t.data(), m_plot_x.data(), n);
         ImPlot::PlotLine("Y", m_plot_t.data(), m_plot_y.data(), n);
         ImPlot::PlotLine("Z", m_plot_t.data(), m_plot_z.data(), n);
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

void TelemetryVisualizer::run() {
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
