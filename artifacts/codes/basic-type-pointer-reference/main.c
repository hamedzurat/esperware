// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 8
#define SLOT_COUNT 4
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the sum of left and right, passed by value.
 */
uint32_t add_by_value(uint32_t left, uint32_t right) { return left + right; }

/*
 * Adds delta to the value that value points to.
 */
void increment_by_pointer(uint32_t *value, uint32_t delta) { *value += delta; }

/*
 * Stores the quotient and remainder of dividend divided by divisor through the
 * output pointers.
 */
void divide_with_out_parameters(uint32_t dividend, uint32_t divisor,
                                uint32_t *quotient, uint32_t *remainder) {
  *quotient = dividend / divisor;
  *remainder = dividend % divisor;
}

/*
 * Swaps the values that first and second point to.
 */
void swap_by_pointer(uint32_t *first, uint32_t *second) {
  uint32_t saved_value = *first;

  *first = *second;
  *second = saved_value;
}

/*
 * Returns the slot at index modulo count, selected through a pointer to
 * pointer.
 */
const uint32_t *select_by_pointer_to_pointer(const uint32_t *const *slots,
                                             size_t count, size_t index) {
  return slots[index % count];
}

/*
 * Returns the sum of the values that each slot points to.
 */
uint32_t sum_through_slots(const uint32_t *const *slots, size_t count) {
  uint32_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += *slots[i];
  }

  return sum;
}

/*
 * Mixes values through every helper. Returns an exit code derived from the
 * total.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  uint32_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = seed * (uint32_t)(i + 1) + 3u;
  }

  const uint32_t *slots[SLOT_COUNT];

  for (size_t i = 0; i < SLOT_COUNT; ++i) {
    slots[i] = &values[(i * 3 + (size_t)argc) % VALUE_COUNT];
  }

  uint32_t counter = values[0];

  increment_by_pointer(&counter, values[1]);

  uint32_t quotient = 0;
  uint32_t remainder = 0;

  divide_with_out_parameters(values[2] + 1u, (values[3] & 0x7u) + 1u, &quotient,
                             &remainder);

  uint32_t left = values[4];
  uint32_t right = values[5];

  swap_by_pointer(&left, &right);

  uint32_t total = add_by_value(values[6], values[7]);

  total += counter;
  total += quotient + remainder;
  total += left * 3u + right;
  total += *select_by_pointer_to_pointer(slots, SLOT_COUNT, (size_t)argc);
  total += sum_through_slots(slots, SLOT_COUNT);

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
