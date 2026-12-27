#include <cstring>
#include <iostream>
#include <thread>
#include "biquad_low_pass.h"
#include "server_visualizer.h"
#include "udp_forwarder.h"
#include "coap_server.h"

struct ServerContext {
   ServerVisualizer &ui;
   BiquadLowPass3D filter;
   UDPForwarder udp;
   double last_cutoff;

   /// @brief Constructs the shared CoAP server state with a 100 Hz / 15 Hz default low-pass filter.
   /// @param visualizer Reference to the GUI visualizer instance.
   explicit ServerContext(ServerVisualizer &visualizer)
      // 100Hz sampling rate, 15Hz cut-off frequency
      : ui(visualizer), filter(100.0, 15.0), last_cutoff(15.0)
   {
   }
};

/// @brief Handles incoming CoAP PUT requests on the telemetry resource, filters samples, updates UI, and forwards via UDP.
/// @param resource CoAP resource receiving the request.
/// @param session Active CoAP session (unused).
/// @param request Incoming CoAP request PDU containing serialized Point payload.
/// @param query URI query string (unused).
/// @param response Outgoing CoAP response PDU.
static void onEndpointPut(coap_resource_t *resource,
                          coap_session_t *session,
                          const coap_pdu_t *request,
                          const coap_string_t *query,
                          coap_pdu_t *response)
{
   // they're used but part of callback, so avoid warning about them not used
   (void) session;
   (void) query;

   auto *srv = static_cast<ServerContext *>(coap_resource_get_userdata(resource));
   size_t len = 0;
   const uint8_t *data = nullptr;

   if (srv != nullptr && coap_get_data(request, &len, &data) && len > 0) {
      if (srv->ui.consumeFilterResetRequest()) {
         srv->filter.reset();
      }

      double current_cutoff = srv->ui.getCutoffHz();
      
      if (current_cutoff != srv->last_cutoff) {
         srv->filter.configure(100.0, current_cutoff);
         srv->last_cutoff = current_cutoff;
      }

      Point raw {};
      uint8_t flags = FLAG_NONE;
      
      if (0 == decode(data, len, raw, flags)) {
         uint8_t out_buf[64];
         
         if (flags & FLAG_END_OF_STREAM) {
            srv->filter.reset();
            srv->ui.notifyEndOfStream();

            size_t eos_len = encode(raw, out_buf, FLAG_END_OF_STREAM);
            
            if (eos_len > 0U) {
               srv->udp.sendNonBlocking(out_buf, eos_len);
            }
         }
         else {
            Point filtered = srv->ui.isFilterEnabled() ? srv->filter.update(raw) : raw;
            srv->ui.pushSample(raw, filtered);           
            size_t out_len = encode(filtered, out_buf, flags);
            
            if (out_len > 0U) {
               srv->udp.sendNonBlocking(out_buf, out_len);
            }
         }
      }
   }

   coap_pdu_set_code(response, COAP_RESPONSE_CODE_CHANGED);
   
   return;
}

/// @brief Recreates the libcoap context and binds the UDP endpoint on 0.0.0.0 (INADDR_ANY) to the specified port.
/// @param ctx Reference to the active libcoap context pointer (freed if non-null).
/// @param srv_ctx Shared server context passed as resource userdata.
/// @param port Target UDP port to bind for CoAP traffic.
/// @return True if context creation and socket binding succeeded, false otherwise.
static bool bindCoapContext(coap_context_t *&ctx, ServerContext &srv_ctx, int port) {
   if (ctx != nullptr) {
      coap_free_context(ctx);
      ctx = nullptr;
   }

   ctx = coap_new_context(nullptr);
   if (ctx == nullptr) {
      srv_ctx.ui.setCoapBindStatus(false, "coap_new_context failed");
      return false;
   }

   coap_address_t dst;
   coap_address_init(&dst);
   dst.addr.sin.sin_family = AF_INET;
   dst.addr.sin.sin_addr.s_addr = INADDR_ANY;
   dst.addr.sin.sin_port = htons(static_cast<uint16_t>(port));

   coap_endpoint_t *ep = coap_new_endpoint(ctx, &dst, COAP_PROTO_UDP);
   if (ep == nullptr) {
      srv_ctx.ui.setCoapBindStatus(false, "Bind failed");
      coap_free_context(ctx);
      ctx = nullptr;
      return false;
   }

   coap_str_const_t *ruri = coap_make_str_const("example_data");
   coap_resource_t *resource = coap_resource_init(ruri, 0);
   coap_resource_set_userdata(resource, &srv_ctx);
   coap_register_handler(resource, COAP_REQUEST_PUT, onEndpointPut);
   coap_add_resource(ctx, resource);

   srv_ctx.ui.setCoapBindStatus(true);
   return true;
}

/// @brief Worker thread routine that manages CoAP socket binding, UDP forwarder updates, and libcoap event polling.
/// @param ui Reference to the ServerVisualizer instance for configuration and sample plotting.
void coapServerWorker(ServerVisualizer &ui) {
   coap_startup();

   coap_context_t *ctx = nullptr;
   ServerContext srv_ctx(ui);

   while (!ui.isStopRequested()) {
      int coap_port = 0;
      if (ui.consumeCoapBindRequest(coap_port)) {
         bindCoapContext(ctx, srv_ctx, coap_port);
      }

      NetEndpoint udp_ep;
      if (ui.consumeUdpForwardRequest(udp_ep)) {
         if (srv_ctx.udp.open(udp_ep.ip.c_str(), static_cast<uint16_t>(udp_ep.port))) {
            ui.setUdpForwardStatus(true);
         }
         else {
            ui.setUdpForwardStatus(false, "Socket open failed");
         }
      }

      if (ctx != nullptr) {
         coap_io_process(ctx, 10); // Bounded 10 ms poll so thread exits cleanly when window closes
      }
      else {
         std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
   }

   if (ctx != nullptr) {
      coap_free_context(ctx);
   }
   coap_cleanup();
}

/// @brief Application entry point; initializes the GUI, spawns the CoAP worker thread, and runs the render loop.
/// @return 0 on clean exit, -1 if visualizer initialization fails.
int main() {
   ServerVisualizer ui(1280, 720, "CAPTURE-24 CoAP Server Monitor");
   
   if (!ui.init()) {
      return -1;
   }

   std::thread server_thread(coapServerWorker, std::ref(ui));
   ui.run();

   if (server_thread.joinable()) {
      server_thread.join();
   }

   return 0;
}
