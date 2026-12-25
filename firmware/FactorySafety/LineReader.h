// Ghep ky tu UART thanh dong lenh, dung bo dem tinh (khong cap phat heap).
#pragma once

#include <ctype.h>
#include <stddef.h>
#include <string.h>

template <size_t N>
class LineReader {
 public:
  // Tra ve true khi da co tron mot dong; doc bang line().
  bool push(char c) {
    if (c == '\r') return false;
    if (c == '\n') {
      const bool ready = !overflow_ && length_ > 0;
      buffer_[ready ? length_ : 0] = '\0';
      length_ = 0;
      overflow_ = false;
      return ready;
    }
    // Dong qua dai: bo den het dong, khong xu ly phan duoi nhu lenh moi.
    if (length_ >= N) overflow_ = true;
    else buffer_[length_++] = c;
    return false;
  }

  const char* line() const { return buffer_; }

  // Bo tien to "CMD:", khoang trang hai dau va doi sang chu hoa.
  const char* command() {
    char* start = trimLeft(buffer_);
    if (strncmp(start, "CMD:", 4) == 0) start = trimLeft(start + 4);
    char* end = start + strlen(start);
    while (end > start && isspace(static_cast<unsigned char>(end[-1]))) --end;
    *end = '\0';
    for (char* p = start; *p; ++p) *p = toupper(static_cast<unsigned char>(*p));
    return start;
  }

 private:
  static char* trimLeft(char* p) {
    while (isspace(static_cast<unsigned char>(*p))) ++p;
    return p;
  }

  char buffer_[N + 1] = {};
  size_t length_ = 0;
  bool overflow_ = false;
};
