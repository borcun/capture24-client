#include <chrono>
    #include <cstdlib>
    #include <iostream>
    #include <memory>
    #include <string>
    #include <thread>
    #include <coap3/coap.h>
    #include "capture24_reader.h"
    #include "coap_client.h"
    #include "client_visualizer.h"

    void streamWorker(ClientVisualizer &ui, long initial_seek_bytes) {
      Capture24Reader reader;
      std::unique_ptr<CoapClient> client;
      Point point {};
      const auto period = std::chrono::milliseconds(10); // 100 Hz
      uint64_t ts_counter = 0U;
      bool file_open = false;
      auto next_tick = std::chrono::steady_clock::now();
      std::string annotation;

      while (!ui.isStopRequested()) {
        // 1. Handle Connect / Disconnect transitions from GUI
        bool want_connected = ui.isConnectRequested();
        if (want_connected && !client) {
          EndpointConfig cfg = ui.getEndpointConfig();
          std::unique_ptr<CoapClient> next_client(new CoapClient(cfg.resource, false));
          if (next_client->connect(cfg.ip, static_cast<uint16_t>(cfg.port))) {
            client = std::move(next_client);
            ui.setConnected(true);
            next_tick = std::chrono::steady_clock::now();
          } else {
            ui.setConnected(false, "Failed to connect to " + cfg.ip + ":" + std::to_string(cfg.port));
          }
        } else if (!want_connected && client) {
          if (file_open) {
            client->send(point, FLAG_END_OF_STREAM);
          }
          client->disconnect();
          client.reset();
          ui.setConnected(false);
        }

        // 2. Handle CSV file selection from GUI file browser
        std::string selected_path;
        if (ui.consumeSelectedFile(selected_path)) {
          if (file_open) {
            if (client) {
              client->send(point, FLAG_END_OF_STREAM);
            }
            reader.close();
            file_open = false;
          }

          if (reader.open(selected_path)) {
            if (initial_seek_bytes > 0) {
              reader.seekBytes(initial_seek_bytes);
              initial_seek_bytes = 0;
            }
            ui.resetSamples();
            ui.setActiveFile(selected_path);
            ts_counter = 0U;
            file_open = true;
            next_tick = std::chrono::steady_clock::now();
          } else {
            std::cerr << "could not open " << selected_path << std::endl;
          }
        }

        // 3. Wait until connected, file is open, and stream is not paused
        if (!client || !file_open || ui.isPaused()) {
          std::this_thread::sleep_for(std::chrono::milliseconds(20));
          next_tick = std::chrono::steady_clock::now();
          continue;
        }

        // 4. Handle Seek +5 min / +30 min requests
        long bytes_to_seek = ui.consumeSeekBytesRequest();
        if (bytes_to_seek > 0) {
          if (!reader.seekBytes(bytes_to_seek)) {
            client->send(point, FLAG_END_OF_STREAM);
            reader.close();
            file_open = false;
            ui.setStreamFinished(true);
            continue;
          }
          next_tick = std::chrono::steady_clock::now();
        }

        // 5. Read next 100 Hz sample and transmit over CoAP
        if (!reader.next(point, annotation)) {
          client->send(point, FLAG_END_OF_STREAM);
          reader.close();
          file_open = false;
          ui.setStreamFinished(true);
          continue;
        }

        point.t = static_cast<double>(ts_counter++) * 0.01;

        auto t0 = std::chrono::steady_clock::now();
        bool ok = client->send(point, FLAG_NONE);
        auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0).count();

        if (dt > 5 || !ok) {
          std::cerr << "[W] send #" << ts_counter << " ok=" << ok << " dt=" << dt << "ms" << std::endl;
        }

        if (!ok) {
          client->disconnect();
          client.reset();
          ui.setConnected(false, "Send error (server unreachable)");
          continue;
        }

        ui.pushSample(point.t, point.x, point.y, point.z, annotation);

        next_tick += period;
        std::this_thread::sleep_until(next_tick);
      }

      if (client) {
        if (file_open) {
          client->send(point, FLAG_END_OF_STREAM);
        }
        client->disconnect();
      }
      if (file_open) {
        reader.close();
      }
    }

    int main(int argc, char **argv) {
      coap_startup();
      coap_set_log_level(COAP_LOG_DEBUG);

      ClientVisualizer ui(1280, 720, "CAPTURE-24 Live CoAP Stream");

      if (!ui.init()) {
        coap_cleanup();
        return -1;
      }

      long initial_seek_bytes = 0;
      if (argc >= 2) {
        ui.requestOpenFile(argv[1]);
      }
      if (argc >= 3) {
        initial_seek_bytes = std::atol(argv[2]);
      }

      std::thread worker(streamWorker, std::ref(ui), initial_seek_bytes);
      ui.run();

      if (worker.joinable()) {
        worker.join();
      }

      coap_cleanup();
      return 0;
    }