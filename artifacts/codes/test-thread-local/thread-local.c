// @esw loop signed array static_local
/* Per-thread state: shows how each TLS access model reads and writes it. */
#include <stdio.h>
#include <stdlib.h>

_Thread_local int tls_counter;
_Thread_local long tls_history[16];
static _Thread_local int tls_depth = 3;

static void record(long value) {
  tls_history[tls_counter % 16] = value;
  tls_counter++;
}

long history_sum(void) {
  long total = 0;
  for (int i = 0; i < 16; i++) {
    total += tls_history[i];
  }
  return total;
}

int next_ticket(void) {
  static _Thread_local int ticket = 100;
  return ticket++;
}

int descend(int levels) {
  if (levels <= 0) {
    return tls_depth;
  }
  tls_depth += levels;
  return descend(levels - 1);
}

int main(int argc, char **argv) {
  int rounds = argc > 1 ? atoi(argv[1]) : 40;
  for (int i = 0; i < rounds; i++) {
    record((long)i * next_ticket());
  }
  printf("%ld %d %d\n", history_sum(), descend(argc + 4), tls_counter);
  return 0;
}
