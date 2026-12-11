#pragma once

#include <string>
#include <coap3/coap.h>
#include "spline_type.h"

class CoapClient {
public:
   /// @brief constructor
   /// @param [in] resource_path - CoAP endpoint name
   /// @param [in] confirmable - flag for waiting ACK from receiver
   CoapClient(const std::string &resource_path, bool confirmable);
   /// @attention any assignent or copy operation is prohibited   
   /// @brief copy constructor
   /// @param [in] other - rvalue object
   CoapClient(const CoapClient &other) = delete;
   /// @brief destructor
   virtual ~CoapClient();
   /// @brief assignment operator
   /// @param [in] other - rvalue object
   /// @return *this
   CoapClient &operator=(const CoapClient &other) = delete;   /// @brief function that connects to CoAP server
   /// @param [in] server_ip - server IP address
   /// @param [in] server_port - server port number
   /// @return true if the connection is done succesfully, otherwise false
   bool connect(const std::string &server_ip, const uint16_t server_port);
   /// @brief function that disconnects server
   void disconnect();
   /// @brief function that sends a single Point sample over CoAP
   /// @remark if connection waits ACK, timeout is set to 50 ms in default
   /// @param [in] point - point sample to be sent
   /// @param [in] flags - connection status of communication channel
   /// @return true if point is sent to server side, otherwise false
   bool send(const Point &sample, uint8_t flags);

private:
   /// resource path of CoAP endpoint
   std::string m_resource_path;
   /// PDU type
   coap_pdu_type_t m_type;
   /// CoAP context
   coap_context_t *m_ctx;
   /// CoAP session
   coap_session_t *m_session;

};
