#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "spline_type.h"

#define CAPTURE24_FILE_BUFFER_SIZE (1024U * 1024U)
#define CAPTURE24_MAX_SINGLE_LINE_LEN (512U)

class Capture24Reader {
public:
   /// @brief default constructor
   Capture24Reader(void);
   /// @brief destructor
   virtual ~Capture24Reader();
   /// @brief function that open sample file
   /// @remark a file buffer option is applied due to huge size of sample files
   /// @param [in] filepath - path of file in CSV format
   /// @return true if the file is opened successfully, otherwise false
   bool open(const std::string &filepath);
   /// @brief function that close the file
   void close();
   /// @brief function that seek bytes inside file
   /// @return true if seeking is done succesfully, otherwise false
   bool seekBytes(long byte_offset);
   bool next(Point &point);
   /// @brief function that gets next accelerometer data inside the file
   /// @param [out] point - point whose X, Y and Z fields filled
   /// @param [out] annotation - activity annotation string if present in CSV row
   /// @return true if next data is captured from the file, otherwise false
   bool next(Point &point, std::string &annotation);

private:
   /// input file pointer
   FILE *m_file;
   char m_io_buffer[CAPTURE24_FILE_BUFFER_SIZE];

   /// @brief copy constructor
   /// @param [in] other - rvalue instance
   Capture24Reader(const Capture24Reader &other);
   /// @brief assignment operator
   /// @param [in] other - rvalue instance
   /// @return *this
   Capture24Reader &operator=(const Capture24Reader &other);
};
