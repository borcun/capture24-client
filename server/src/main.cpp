#include <cstring>
#include <iostream>
#include <thread>
#include <coap3/coap.h>
#include "biquad_low_pass.h"
#include "server_visualizer.h"
#include "udp_forwarder.h"

struct ServerContext {
   ServerVisualizer &ui;
   BiquadLowPass3D filter;
   UDPForwarder udp;
   double last_cutoff;

   explicit ServerContext(ServerVisualizer &visualizer)
      : ui(visualizer), filter(100.0, 15.0), last_cutoff(15.0) {}
};

static void onExampleDataPut(coap_resource_t *resource,
                             coap_session_t *session,
                             const coap_pdu_t *request,
                             const coap_string_t *query,
                             coap_pdu_t *response) {
   (void)session;
   (void)query;

   auto *srv = static_cast<ServerContext *>(coap_resource_get_userdata(resource));
   size_t len = 0;
   const uint8_t *data = nullptr;

   if (!srv->udp.open("127.0.0.1", 9000)) {
      std::cerr << "Warning: failed to open UDP forwarder" << std::endl;
   }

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
      
      if (decode(data, len, raw, flags)) {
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

void coapServerWorker(ServerVisualizer &ui) {
   coap_startup();

   coap_context_t *ctx = coap_new_context(nullptr);
   coap_address_t dst;
   coap_address_init(&dst);
   dst.addr.sin.sin_family = AF_INET;
   dst.addr.sin.sin_addr.s_addr = INADDR_ANY;
   dst.addr.sin.sin_port = htons(5683);

   coap_endpoint_t *ep = coap_new_endpoint(ctx, &dst, COAP_PROTO_UDP);
   if (ep == nullptr) {
      std::cerr << "Failed to bind UDP 5683" << std::endl;
      coap_free_context(ctx);
      coap_cleanup();
      return;
   }

   ServerContext srv_ctx(ui);
   coap_str_const_t *ruri = coap_make_str_const("example_data");
   coap_resource_t *resource = coap_resource_init(ruri, 0);
   coap_resource_set_userdata(resource, &srv_ctx);
   coap_register_handler(resource, COAP_REQUEST_PUT, onExampleDataPut);
   coap_add_resource(ctx, resource);

   while (!ui.isStopRequested()) {
      coap_io_process(ctx, 10); // Bounded 10 ms poll so thread exits cleanly when window closes
   }

   coap_free_context(ctx);
   coap_cleanup();
}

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
