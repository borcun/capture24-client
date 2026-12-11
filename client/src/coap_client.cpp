#include "coap_client.h"
#include <arpa/inet.h>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

CoapClient::CoapClient(const std::string &resource_path, bool confirmable)
{
  m_ctx = nullptr;
  m_session = nullptr;
  m_resource_path = resource_path;
  m_type = confirmable ? COAP_MESSAGE_CON : COAP_MESSAGE_NON;
}

CoapClient::~CoapClient() {
  disconnect();
}

bool CoapClient::connect(const std::string &server_ip, const uint16_t server_port) {
  if (m_session != nullptr) {
    return true;
  }

  coap_startup();
  m_ctx = coap_new_context(nullptr);
  
  if (m_ctx == nullptr) {
    std::cerr << "Error: Failed to create CoAP context.\n";
    coap_cleanup();
    return false;
  }

  coap_address_t dst;

  coap_address_init(&dst);
  dst.addr.sin.sin_family = AF_INET;
  dst.addr.sin.sin_port = htons(server_port);

  if (inet_pton(AF_INET, server_ip.c_str(), &dst.addr.sin.sin_addr) != 1) {
    std::cerr << "Error: Invalid IPv4 address: " << server_ip << "\n";
    disconnect();
    return false;
  }

  m_session = coap_new_client_session(m_ctx, nullptr, &dst, COAP_PROTO_UDP);
  
  if (m_session == nullptr) {
    std::cerr << "Error: Failed to create CoAP session.\n";
    disconnect();
    return false;
  }

  return true;
}

void CoapClient::disconnect() {
  if (m_session != nullptr) {
    coap_session_release(m_session);
    m_session = nullptr;
  }
  
  if (m_ctx != nullptr) {
    coap_free_context(m_ctx);
    m_ctx = nullptr;
    coap_cleanup();
  }

  return;
}

bool CoapClient::send(const Point &point, uint8_t flags) {
  if (m_session == nullptr) {
    std::cerr << "Error: CoapClient is not connected.\n";
    return false;
  }

  uint8_t payload[CAPTURE24_WIRE_SIZE];
  uint8_t fmt_buf[2];
  coap_pdu_t *pdu = coap_pdu_init(m_type,
                                  COAP_REQUEST_CODE_PUT,
                                  coap_new_message_id(m_session),
                                  coap_session_max_pdu_size(m_session));
  if (pdu == nullptr) {
    return false;
  }

  if (!m_resource_path.empty()) {
    coap_add_option(pdu,
                    COAP_OPTION_URI_PATH,
                    m_resource_path.size(),
                    reinterpret_cast<const uint8_t *>(m_resource_path.c_str()));
  }

  coap_add_option(pdu,
                  COAP_OPTION_CONTENT_FORMAT,
                  coap_encode_var_safe(fmt_buf, sizeof(fmt_buf), COAP_MEDIATYPE_APPLICATION_OCTET_STREAM),
                  fmt_buf);

  encode(point, payload, flags);

  if (coap_add_data(pdu, CAPTURE24_WIRE_SIZE, payload) == 0) {
    coap_delete_pdu(pdu);
    return false;
  }

  if (coap_send(m_session, pdu) == COAP_INVALID_MID) {
    return false;
  }

  coap_io_process(m_ctx, m_type == COAP_MESSAGE_CON ? 50 : 0);
  
  return true;
}
