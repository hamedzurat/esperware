// @esw loop signed array struct
/* Integer-only code: struct copies and small leaf functions under register and
 * frame options. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct packet {
  uint64_t id;
  uint64_t stamp;
  uint32_t flags[8];
  char name[24];
};

static struct packet queue[32];

void packet_copy(struct packet *to, const struct packet *from) { *to = *from; }

void packet_clear(struct packet *p) { memset(p, 0, sizeof *p); }

uint32_t leaf_mix(uint32_t a, uint32_t b) {
  volatile uint32_t scratch[4];
  scratch[0] = a ^ (b << 7);
  scratch[1] = scratch[0] + (a >> 3);
  scratch[2] = scratch[1] * 2654435761u;
  scratch[3] = scratch[2] ^ b;
  return scratch[3];
}

uint64_t checksum(const struct packet *p, int count) {
  uint64_t sum = 0;
  for (int i = 0; i < count; i++) {
    sum += p[i].id * 31 + p[i].stamp;
    for (int f = 0; f < 8; f++) {
      sum ^= leaf_mix(p[i].flags[f], (uint32_t)f);
    }
  }
  return sum;
}

int main(int argc, char **argv) {
  for (int i = 0; i < 32; i++) {
    packet_clear(&queue[i]);
    queue[i].id = (uint64_t)(i * argc);
    queue[i].stamp = (uint64_t)i << 20;
    queue[i].flags[i % 8] = (uint32_t)argc;
    strncpy(queue[i].name, argv[0], sizeof queue[i].name - 1);
  }
  packet_copy(&queue[0], &queue[argc % 32]);
  printf("%llu %s\n", (unsigned long long)checksum(queue, 32), queue[0].name);
  return 0;
}
