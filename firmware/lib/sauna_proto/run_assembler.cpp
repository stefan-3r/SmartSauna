#include "run_assembler.h"
#include <string.h>

void RunAssembler::feed(const uint8_t* d, size_t n, int64_t nowUs) {
  if (!d || n == 0) return;
  for (size_t i = 0; i < n; i++) {
    if (!have_) { have_ = true; startUs_ = nowUs; len_ = 0; cut_ = false; }
    if (len_ < CAP) { run_[len_] = d[i]; err_[len_] = 0; len_++; }
    else if (!cut_) { cut_ = true; truncated_++; }
  }
  lastUs_ = nowUs;
}

void RunAssembler::seedOwn(const uint8_t* d, size_t n, int64_t tStartUs, int64_t nowUs) {
  if (!d || n == 0 || n > MAX_HALF) return;
  memcpy(run_, d, n); memset(err_, 0, n); len_ = n;
  have_ = true; own_ = true; cut_ = false; startUs_ = tStartUs; lastUs_ = nowUs;
}

bool RunAssembler::poll(int64_t nowUs, Telegram& out) {
  if (!have_ || nowUs - lastUs_ <= gapUs_) return false;
  Telegram t;
  t.id = nextId_++;
  t.t_us = startUs_;
  parseRun(run_, err_, len_, t);
  t.own = own_;
  have_ = false; own_ = false; len_ = 0;
  out = t;
  return true;
}
