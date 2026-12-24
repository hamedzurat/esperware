#include <stddef.h>
#include <stdint.h>

#define CQ_POW2_CAP 16u
#define CQ_POW2_MASK (CQ_POW2_CAP - 1u)
#define CQ_ARB_CAP 13u

typedef struct {
  int32_t data[CQ_ARB_CAP];
  size_t head;
  size_t tail;
  size_t count;
} cq_arb;

typedef struct {
  int32_t data[CQ_POW2_CAP];
  size_t head;
  size_t tail;
  size_t count;
} cq_pow2;

typedef struct {
  int32_t data[CQ_POW2_CAP];
  uint32_t head;
  uint32_t tail;
} cq_mirror;

// Variants contrast modulo vs branch vs mask wrap, count vs sentinel vs
// free-running full checks, and single vs split scans.
int cq_push_modulo(cq_arb *q, int32_t value) {
  if (q->count == CQ_ARB_CAP)
    return 0;
  q->data[q->tail] = value;
  q->tail = (q->tail + 1u) % CQ_ARB_CAP;
  q->count += 1u;
  return 1;
}

int cq_push_branch(cq_arb *q, int32_t value) {
  if (q->count == CQ_ARB_CAP)
    return 0;
  q->data[q->tail] = value;
  size_t next = q->tail + 1u;
  if (next == CQ_ARB_CAP)
    next = 0u;
  q->tail = next;
  q->count += 1u;
  return 1;
}

int cq_push_mask(cq_pow2 *q, int32_t value) {
  if (q->count == CQ_POW2_CAP)
    return 0;
  q->data[q->tail] = value;
  q->tail = (q->tail + 1u) & CQ_POW2_MASK;
  q->count += 1u;
  return 1;
}

int cq_pop_count(cq_pow2 *q, int32_t *out) {
  if (q->count == 0u)
    return 0;
  *out = q->data[q->head];
  q->head = (q->head + 1u) & CQ_POW2_MASK;
  q->count -= 1u;
  return 1;
}

int cq_push_sentinel_slot(cq_mirror *q, int32_t value) {
  uint32_t next = (q->tail + 1u) & CQ_POW2_MASK;
  if (next == (q->head & CQ_POW2_MASK))
    return 0;
  q->data[q->tail & CQ_POW2_MASK] = value;
  q->tail += 1u;
  return 1;
}

int cq_push_mirror_index(cq_mirror *q, int32_t value) {
  // Free-running unsigned counters distinguish empty (==) from full (diff ==
  // CAP) without a count field.
  if ((uint32_t)(q->tail - q->head) == CQ_POW2_CAP)
    return 0;
  q->data[q->tail & CQ_POW2_MASK] = value;
  q->tail += 1u;
  return 1;
}

int cq_pop_mirror_index(cq_mirror *q, int32_t *out) {
  if (q->head == q->tail)
    return 0;
  *out = q->data[q->head & CQ_POW2_MASK];
  q->head += 1u;
  return 1;
}

int cq_push_overwrite(cq_mirror *q, int32_t value) {
  int dropped = 0;
  if ((uint32_t)(q->tail - q->head) == CQ_POW2_CAP) {
    q->head += 1u;
    dropped = 1;
  }
  q->data[q->tail & CQ_POW2_MASK] = value;
  q->tail += 1u;
  return dropped;
}

size_t cq_bulk_write_loop(cq_pow2 *q, const int32_t *src, size_t n) {
  size_t space = CQ_POW2_CAP - q->count;
  size_t take = n < space ? n : space;
  for (size_t i = 0u; i < take; ++i) {
    q->data[q->tail] = src[i];
    q->tail = (q->tail + 1u) & CQ_POW2_MASK;
  }
  q->count += take;
  return take;
}

size_t cq_bulk_write_split(cq_pow2 *q, const int32_t *src, size_t n) {
  size_t space = CQ_POW2_CAP - q->count;
  size_t take = n < space ? n : space;
  size_t first = CQ_POW2_CAP - q->tail;
  if (first > take)
    first = take;
  for (size_t i = 0u; i < first; ++i)
    q->data[q->tail + i] = src[i];
  size_t second = take - first;
  for (size_t i = 0u; i < second; ++i)
    q->data[i] = src[first + i];
  q->tail = (q->tail + take) & CQ_POW2_MASK;
  q->count += take;
  return take;
}

uint32_t cq_sum_index(const cq_arb *q) {
  uint32_t sum = 0u;
  for (size_t i = 0u; i < q->count; ++i) {
    size_t idx = (q->head + i) % CQ_ARB_CAP;
    sum += (uint32_t)q->data[idx];
  }
  return sum;
}

uint32_t cq_sum_split(const cq_pow2 *q) {
  uint32_t sum = 0u;
  size_t first = CQ_POW2_CAP - q->head;
  if (first > q->count)
    first = q->count;
  for (size_t i = 0u; i < first; ++i)
    sum += (uint32_t)q->data[q->head + i];
  size_t second = q->count - first;
  for (size_t i = 0u; i < second; ++i)
    sum += (uint32_t)q->data[i];
  return sum;
}

int32_t cq_peek_offset(const cq_mirror *q, uint32_t offset) {
  uint32_t used = (uint32_t)(q->tail - q->head);
  if (used == 0u || offset >= used)
    return 0;
  return q->data[(q->head + offset) & CQ_POW2_MASK];
}

int main(int argc, char **argv) {
  int32_t seed = (int32_t)argc + (int32_t)(unsigned char)argv[0][0];
  int32_t inputs[24];
  for (size_t i = 0u; i < 24u; ++i)
    inputs[i] = seed + (int32_t)(i * 3u + 1u);

  uint32_t acc = 0u;

  cq_arb qa = {{0}, 0u, 0u, 0u};
  qa.head = (size_t)((uint32_t)seed % CQ_ARB_CAP);
  qa.tail = qa.head;
  for (size_t i = 0u; i < 8u; ++i)
    acc += (uint32_t)cq_push_modulo(&qa, inputs[i]);
  for (size_t i = 8u; i < 16u; ++i)
    acc += (uint32_t)cq_push_branch(&qa, inputs[i]);
  acc += cq_sum_index(&qa);

  cq_pow2 qp = {{0}, 0u, 0u, 0u};
  qp.head = (size_t)((uint32_t)seed & CQ_POW2_MASK);
  qp.tail = qp.head;
  for (size_t i = 0u; i < 6u; ++i)
    acc += (uint32_t)cq_push_mask(&qp, inputs[i]);
  int32_t popped = 0;
  if (cq_pop_count(&qp, &popped))
    acc += (uint32_t)popped;
  acc += (uint32_t)cq_bulk_write_loop(&qp, inputs + 6u, 5u);
  acc += (uint32_t)cq_bulk_write_split(&qp, inputs + 11u, 8u);
  acc += cq_sum_split(&qp);

  cq_mirror qs = {{0}, 0u, 0u};
  qs.head = (uint32_t)seed & CQ_POW2_MASK;
  qs.tail = qs.head;
  for (size_t i = 0u; i < 18u; ++i)
    acc += (uint32_t)cq_push_sentinel_slot(&qs, inputs[i]);
  acc += (uint32_t)cq_peek_offset(&qs, (uint32_t)seed & 7u);

  cq_mirror qm = {{0}, 0u, 0u};
  qm.head = (uint32_t)seed * 17u;
  qm.tail = qm.head;
  for (size_t i = 0u; i < 18u; ++i)
    acc += (uint32_t)cq_push_mirror_index(&qm, inputs[i]);
  for (size_t i = 18u; i < 24u; ++i)
    acc += (uint32_t)cq_push_overwrite(&qm, inputs[i]);
  if (cq_pop_mirror_index(&qm, &popped))
    acc += (uint32_t)popped;
  acc += (uint32_t)cq_peek_offset(&qm, (uint32_t)(seed + 3) & 7u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
