#include "capture24_reader.h"

Capture24Reader::Capture24Reader(void) {
   m_file = nullptr;
}

Capture24Reader::Capture24Reader(const Capture24Reader &other) {
   // do nothing
}

Capture24Reader::~Capture24Reader() {
   close();
}

bool Capture24Reader::open(const std::string &filepath) {
   close();
  
   if (nullptr == (m_file = fopen(filepath.c_str(), "rb"))) {
      return false;
   }

   // specifies a buffer for file stream
   // buf is filled when an input operation is requested and the buf is empty
   setvbuf(m_file, m_io_buffer, _IOFBF, CAPTURE24_FILE_BUFFER_SIZE);

   char header[CAPTURE24_MAX_SINGLE_LINE_LEN];

   // skip one line header into csv file
   if (fgets(header, sizeof(header), m_file) == nullptr) {
      close();
      return false;
   }

   return true;
}

void Capture24Reader::close() {
   if (m_file != nullptr) {
      fclose(m_file);
      m_file = nullptr;
   }
}

bool Capture24Reader::seekBytes(long byte_offset) {
   if (m_file == nullptr || byte_offset <= 0) {
      return false;
   }

   if (fseek(m_file, byte_offset, SEEK_CUR) != 0) {
      return false;
   }

   // Discard partial line where fseek landed so next() starts at a clean row
   char discard[CAPTURE24_MAX_SINGLE_LINE_LEN];
   return (fgets(discard, sizeof(discard), m_file) != nullptr);
}

Capture24Reader &Capture24Reader::operator=(const Capture24Reader &other) {
   return *this;
}

bool Capture24Reader::next(Point &point) {
   std::string ignored;
   return next(point, ignored);
}

bool Capture24Reader::next(Point &point, std::string &annotation) {
   if (m_file == nullptr) {
      return false;
   }

   char line[CAPTURE24_MAX_SINGLE_LINE_LEN];

   if (fgets(line, sizeof(line), m_file) == nullptr) {
      return false; // EOF
   }

   // ignore timestamp
   char *comma = std::strchr(line, ',');
   if (comma == nullptr) { return false; }

   char *cursor = comma + 1;
   char *end_ptr = nullptr;

   // 2. X (g)
   point.x = std::strtod(cursor, &end_ptr);
   if (end_ptr == cursor || *end_ptr != ',') { return false; }
  
   cursor = end_ptr + 1;

   // 3. Y (g)
   point.y = std::strtod(cursor, &end_ptr);
   if (end_ptr == cursor || *end_ptr != ',') { return false; }
  
   cursor = end_ptr + 1;

   // 4. Z (g)
   point.z = std::strtod(cursor, &end_ptr);
   if (end_ptr == cursor) { return false; }

   // 5. Optional annotation column (after 4th comma)
   annotation.clear();
   if (*end_ptr == ',') {
      const char *ann_start = end_ptr + 1;
      size_t len = std::strcspn(ann_start, "\r\n");

      while (len > 0U && (ann_start[0] == '"' || ann_start[0] == ' ')) {
         ++ann_start;
         --len;
      }
      while (len > 0U && (ann_start[len - 1U] == '"' || ann_start[len - 1U] == ' ')) {
         --len;
      }

      if (len > 0U) {
         annotation.assign(ann_start, len);
      }
   }

   return true;
}
