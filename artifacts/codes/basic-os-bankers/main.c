// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define MAX_PROCESS_COUNT 16
#define MAX_RESOURCE_COUNT 8
#define MAX_ELEMENT_COUNT 64
#define MAIN_PROCESS_COUNT 8u
#define MAIN_RESOURCE_COUNT 4u

/*
 * Fills need with maximum_need minus allocation, one row at a time.
 */
void compute_need_row_major(const int32_t *allocation,
                            const int32_t *maximum_need, int32_t *need,
                            size_t process_count, size_t resource_count) {
  for (size_t process_index = 0; process_index < process_count;
       ++process_index) {
    size_t row_start = process_index * resource_count;

    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      need[row_start + resource_index] =
          maximum_need[row_start + resource_index] -
          allocation[row_start + resource_index];
    }
  }
}

/*
 * Fills need with maximum_need minus allocation, walking the flat arrays with
 * pointers.
 */
void compute_need_pointer(const int32_t *allocation,
                          const int32_t *maximum_need, int32_t *need,
                          size_t process_count, size_t resource_count) {
  size_t element_count = process_count * resource_count;
  const int32_t *allocation_pointer = allocation;
  const int32_t *maximum_need_pointer = maximum_need;
  int32_t *need_pointer = need;
  const int32_t *end_pointer = need + element_count;

  while (need_pointer != end_pointer) {
    *need_pointer++ = *maximum_need_pointer++ - *allocation_pointer++;
  }
}

/*
 * Returns 1 when every need in need_row is at most the matching work value,
 * otherwise 0.
 */
int process_fits_branch(const int32_t *need_row, const int32_t *work_available,
                        size_t resource_count) {
  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    if (need_row[resource_index] > work_available[resource_index]) {
      return 0;
    }
  }

  return 1;
}

/*
 * Returns 1 when every need in need_row is at most the matching work value,
 * computed without branches.
 */
int process_fits_branchless(const int32_t *need_row,
                            const int32_t *work_available,
                            size_t resource_count) {
  uint32_t is_fitting = 1u;

  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    is_fitting &=
        (uint32_t)(need_row[resource_index] <= work_available[resource_index]);
  }

  return (int)is_fitting;
}

/*
 * Returns 1 when four needs fit the work values, using four unrolled
 * comparisons.
 */
int process_fits_fixed_four_resources(const int32_t *need_row,
                                      const int32_t *work_available) {
  uint32_t is_fitting = (uint32_t)(need_row[0] <= work_available[0]);

  is_fitting &= (uint32_t)(need_row[1] <= work_available[1]);
  is_fitting &= (uint32_t)(need_row[2] <= work_available[2]);
  is_fitting &= (uint32_t)(need_row[3] <= work_available[3]);

  return (int)is_fitting;
}

/*
 * Returns the first unfinished process whose need fits the work values, or
 * process_count if none fits.
 */
size_t find_runnable_linear(const int32_t *need, const int32_t *work_available,
                            const uint8_t *finished, size_t process_count,
                            size_t resource_count) {
  for (size_t process_index = 0; process_index < process_count;
       ++process_index) {
    if (finished[process_index] != 0u) {
      continue;
    }

    if (process_fits_branch(need + process_index * resource_count,
                            work_available, resource_count)) {
      return process_index;
    }
  }

  return process_count;
}

/*
 * Returns the lowest pending process whose need fits the work values, or
 * process_count if none fits. Scans the pending_mask bits from lowest to
 * highest.
 */
size_t find_runnable_bitset(const int32_t *need, const int32_t *work_available,
                            uint64_t pending_mask, size_t process_count,
                            size_t resource_count) {
  while (pending_mask != 0u) {
    size_t process_index = 0;
    uint64_t lowest_set_bit = pending_mask & (0u - pending_mask);
    uint64_t shifted_bit = lowest_set_bit;

    while (shifted_bit > 1u) {
      shifted_bit >>= 1u;
      ++process_index;
    }

    if (process_index < process_count &&
        process_fits_branchless(need + process_index * resource_count,
                                work_available, resource_count)) {
      return process_index;
    }

    pending_mask &= ~lowest_set_bit;
  }

  return process_count;
}

/*
 * Returns 1 when the state is safe, meaning every process can finish in some
 * order, otherwise 0.
 */
int safety_check_basic(const int32_t *allocation, const int32_t *need,
                       const int32_t *available, size_t process_count,
                       size_t resource_count) {
  int32_t work_available[MAX_RESOURCE_COUNT];
  uint8_t finished[MAX_PROCESS_COUNT];

  for (size_t i = 0; i < resource_count; ++i) {
    work_available[i] = available[i];
  }

  for (size_t i = 0; i < process_count; ++i) {
    finished[i] = 0;
  }

  for (size_t i = 0; i < process_count; ++i) {
    size_t process_index = find_runnable_linear(need, work_available, finished,
                                                process_count, resource_count);

    if (process_index == process_count) {
      return 0;
    }

    const int32_t *allocation_row = allocation + process_index * resource_count;

    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      work_available[resource_index] += allocation_row[resource_index];
    }

    finished[process_index] = 1;
  }

  return 1;
}

/*
 * Writes a finishing order to sequence and returns how many processes finished.
 * A return value below process_count means the state is unsafe.
 */
size_t safety_check_sequence(const int32_t *allocation, const int32_t *need,
                             const int32_t *available, size_t process_count,
                             size_t resource_count, uint8_t *sequence) {
  int32_t work_available[MAX_RESOURCE_COUNT];
  uint8_t finished[MAX_PROCESS_COUNT];

  for (size_t i = 0; i < resource_count; ++i) {
    work_available[i] = available[i];
  }

  for (size_t i = 0; i < process_count; ++i) {
    finished[i] = 0;
  }

  size_t finished_count = 0;

  while (finished_count < process_count) {
    size_t process_index = find_runnable_linear(need, work_available, finished,
                                                process_count, resource_count);

    if (process_index == process_count) {
      break;
    }

    const int32_t *allocation_row = allocation + process_index * resource_count;

    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      work_available[resource_index] += allocation_row[resource_index];
    }

    finished[process_index] = 1;
    sequence[finished_count++] = (uint8_t)process_index;
  }

  return finished_count;
}

/*
 * Returns 1 when the state is safe, using the bitset search for runnable
 * processes, otherwise 0.
 */
int safety_check_bitset(const int32_t *allocation, const int32_t *need,
                        const int32_t *available, size_t process_count,
                        size_t resource_count) {
  int32_t work_available[MAX_RESOURCE_COUNT];

  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    work_available[resource_index] = available[resource_index];
  }

  uint64_t pending_processes = (UINT64_C(1) << process_count) - 1u;

  while (pending_processes != 0u) {
    size_t process_index = find_runnable_bitset(
        need, work_available, pending_processes, process_count, resource_count);

    if (process_index == process_count) {
      return 0;
    }

    const int32_t *allocation_row = allocation + process_index * resource_count;

    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      work_available[resource_index] += allocation_row[resource_index];
    }

    pending_processes &= ~(UINT64_C(1) << process_index);
  }

  return 1;
}

/*
 * Grants request to process_index on a copy of the state and returns 1 when the
 * result is safe, otherwise 0. The input arrays are left unchanged.
 */
int request_try_copy(const int32_t *allocation, const int32_t *need,
                     const int32_t *available, size_t process_count,
                     size_t resource_count, size_t process_index,
                     const int32_t *request) {
  size_t row_start = process_index * resource_count;

  if (!process_fits_branch(request, need + row_start, resource_count) ||
      !process_fits_branch(request, available, resource_count)) {
    return 0;
  }

  int32_t allocation_copy[MAX_ELEMENT_COUNT];
  int32_t need_copy[MAX_ELEMENT_COUNT];
  int32_t available_copy[MAX_RESOURCE_COUNT];
  size_t element_count = process_count * resource_count;

  for (size_t i = 0; i < element_count; ++i) {
    allocation_copy[i] = allocation[i];
    need_copy[i] = need[i];
  }

  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    available_copy[resource_index] =
        available[resource_index] - request[resource_index];
    allocation_copy[row_start + resource_index] += request[resource_index];
    need_copy[row_start + resource_index] -= request[resource_index];
  }

  return safety_check_basic(allocation_copy, need_copy, available_copy,
                            process_count, resource_count);
}

/*
 * Grants request to process_index in place, checks safety, and restores the
 * state if it is unsafe. Returns 1 when the grant is kept, otherwise 0.
 */
int request_try_rollback(int32_t *allocation, int32_t *need, int32_t *available,
                         size_t process_count, size_t resource_count,
                         size_t process_index, const int32_t *request) {
  size_t row_start = process_index * resource_count;

  if (!process_fits_branchless(request, need + row_start, resource_count) ||
      !process_fits_branchless(request, available, resource_count)) {
    return 0;
  }

  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    available[resource_index] -= request[resource_index];
    allocation[row_start + resource_index] += request[resource_index];
    need[row_start + resource_index] -= request[resource_index];
  }

  int is_safe = safety_check_bitset(allocation, need, available, process_count,
                                    resource_count);

  if (!is_safe) {
    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      available[resource_index] += request[resource_index];
      allocation[row_start + resource_index] -= request[resource_index];
      need[row_start + resource_index] += request[resource_index];
    }
  }

  return is_safe;
}

/*
 * Runs every banker's algorithm variant on generated state and returns an exit
 * code from the results.
 */
int main(int argc, char **argv) {
  const size_t process_count = MAIN_PROCESS_COUNT;
  const size_t resource_count = MAIN_RESOURCE_COUNT;
  int32_t allocation[MAIN_PROCESS_COUNT * MAIN_RESOURCE_COUNT];
  int32_t maximum_need[MAIN_PROCESS_COUNT * MAIN_RESOURCE_COUNT];
  int32_t row_major_need[MAIN_PROCESS_COUNT * MAIN_RESOURCE_COUNT];
  int32_t pointer_need[MAIN_PROCESS_COUNT * MAIN_RESOURCE_COUNT];
  int32_t available[MAIN_RESOURCE_COUNT];
  int32_t request[MAIN_RESOURCE_COUNT];
  uint8_t sequence[MAIN_PROCESS_COUNT];
  int32_t base_value = (int32_t)((unsigned)argc & 0x3u);

  for (size_t process_index = 0; process_index < process_count;
       ++process_index) {
    for (size_t resource_index = 0; resource_index < resource_count;
         ++resource_index) {
      size_t element_index = process_index * resource_count + resource_index;
      int32_t allocation_value =
          (int32_t)((process_index + resource_index + (size_t)base_value) % 3u);

      allocation[element_index] = allocation_value;
      maximum_need[element_index] =
          allocation_value + 1 +
          (int32_t)((process_index * 2u + resource_index) % 4u);
    }
  }

  for (size_t resource_index = 0; resource_index < resource_count;
       ++resource_index) {
    available[resource_index] = 4 + base_value + (int32_t)(resource_index & 1u);
    request[resource_index] =
        (int32_t)((resource_index + (size_t)base_value) & 1u);
  }

  compute_need_row_major(allocation, maximum_need, row_major_need,
                         process_count, resource_count);
  compute_need_pointer(allocation, maximum_need, pointer_need, process_count,
                       resource_count);

  int fixed_four_fits =
      process_fits_fixed_four_resources(row_major_need, available);
  int basic_safe = safety_check_basic(allocation, row_major_need, available,
                                      process_count, resource_count);
  int bitset_safe = safety_check_bitset(allocation, pointer_need, available,
                                        process_count, resource_count);
  size_t finished_count =
      safety_check_sequence(allocation, row_major_need, available,
                            process_count, resource_count, sequence);
  int copy_grant = request_try_copy(allocation, row_major_need, available,
                                    process_count, resource_count, 1u, request);
  int rollback_grant =
      request_try_rollback(allocation, pointer_need, available, process_count,
                           resource_count, 2u, request);

  uint32_t accumulated_value =
      (uint32_t)fixed_four_fits + (uint32_t)basic_safe * 2u +
      (uint32_t)bitset_safe * 4u + (uint32_t)finished_count * 3u +
      (uint32_t)copy_grant * 5u + (uint32_t)rollback_grant * 7u;

  for (size_t i = 0; i < finished_count; ++i) {
    accumulated_value += (uint32_t)sequence[i] * (uint32_t)(i + 1u);
  }

  return (int)(accumulated_value & 0x7fu) + (argv[0][0] == 0);
}
