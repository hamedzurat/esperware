// @esw loop array enum
#include <stddef.h>
#include <stdint.h>

/*
 * Sets degree to each vertex's degree in the tree and returns the number of
 * leaves.
 */
static uint32_t prufer_build_degrees(const uint32_t *edge_from,
                                     const uint32_t *edge_to,
                                     size_t vertex_count, uint32_t *degree) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    degree[i] = 0u;
  }

  for (size_t i = 0u; i + 1u < vertex_count; ++i) {
    degree[edge_from[i]] += 1u;
    degree[edge_to[i]] += 1u;
  }

  uint32_t leaf_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    leaf_count += (degree[i] == 1u) ? 1u : 0u;
  }

  return leaf_count;
}

/*
 * Pushes value onto the min heap and grows *heap_size by one.
 */
static void min_heap_push(uint32_t *heap, size_t *heap_size, uint32_t value) {
  size_t index = (*heap_size)++;
  heap[index] = value;

  while (index > 0u) {
    size_t parent_index = (index - 1u) >> 1u;

    if (heap[parent_index] <= heap[index]) {
      break;
    }

    uint32_t saved_value = heap[parent_index];
    heap[parent_index] = heap[index];
    heap[index] = saved_value;
    index = parent_index;
  }
}

/*
 * Removes the smallest value from the min heap and shrinks *heap_size by one.
 * Returns the removed value.
 */
static uint32_t min_heap_pop(uint32_t *heap, size_t *heap_size) {
  uint32_t popped_value = heap[0];
  heap[0] = heap[--(*heap_size)];
  size_t index = 0u;

  while ((index << 1u) + 1u < *heap_size) {
    size_t left_child = (index << 1u) + 1u;
    size_t right_child = left_child + 1u;
    size_t smaller_child =
        (right_child < *heap_size && heap[right_child] < heap[left_child])
            ? right_child
            : left_child;

    if (heap[index] <= heap[smaller_child]) {
      break;
    }

    uint32_t saved_value = heap[index];
    heap[index] = heap[smaller_child];
    heap[smaller_child] = saved_value;
    index = smaller_child;
  }

  return popped_value;
}

/*
 * Builds the Prufer code by removing the lowest-numbered leaf each step, found
 * with a linear scan. Writes the code to code and returns the sum of its
 * values.
 */
static uint32_t prufer_encode_linear_scan(const uint32_t *edge_from,
                                          const uint32_t *edge_to,
                                          size_t vertex_count, uint32_t *code,
                                          uint32_t *degree) {
  prufer_build_degrees(edge_from, edge_to, vertex_count, degree);

  uint32_t sum = 0u;

  for (size_t step = 0u; step + 2u < vertex_count; ++step) {
    uint32_t leaf = 0u;

    while (leaf < vertex_count && degree[leaf] != 1u) {
      leaf += 1u;
    }

    uint32_t neighbor = 0u;

    for (size_t edge_index = 0u; edge_index + 1u < vertex_count; ++edge_index) {
      if (edge_from[edge_index] == leaf && degree[edge_to[edge_index]] > 0u) {
        neighbor = edge_to[edge_index];
        break;
      }

      if (edge_to[edge_index] == leaf && degree[edge_from[edge_index]] > 0u) {
        neighbor = edge_from[edge_index];
        break;
      }
    }

    degree[leaf] = 0u;
    degree[neighbor] -= 1u;
    code[step] = neighbor;
    sum += neighbor;
  }

  return sum;
}

/*
 * Builds the Prufer code by removing the lowest-numbered leaf each step, found
 * with a min heap. Writes the code to code and returns the sum of its values.
 */
static uint32_t prufer_encode_min_heap(const uint32_t *adjacency,
                                       const uint32_t *offsets,
                                       size_t vertex_count, uint32_t *code,
                                       uint32_t *degree, uint32_t *heap) {
  size_t heap_size = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    degree[i] = offsets[i + 1u] - offsets[i];

    if (degree[i] == 1u) {
      min_heap_push(heap, &heap_size, (uint32_t)i);
    }
  }

  uint32_t sum = 0u;

  for (size_t step = 0u; step + 2u < vertex_count; ++step) {
    uint32_t leaf = min_heap_pop(heap, &heap_size);
    degree[leaf] = 0u;

    for (uint32_t adjacency_index = offsets[leaf];
         adjacency_index < offsets[leaf + 1u]; ++adjacency_index) {
      uint32_t neighbor = adjacency[adjacency_index];

      if (degree[neighbor] > 0u) {
        degree[neighbor] -= 1u;
        code[step] = neighbor;
        sum += neighbor;

        if (degree[neighbor] == 1u) {
          min_heap_push(heap, &heap_size, neighbor);
        }

        break;
      }
    }
  }

  return sum;
}

/*
 * Builds the Prufer code from a parent array, walking the leaf pointer forward
 * through the vertices. Writes the code to code and returns the sum of its
 * values.
 */
static uint32_t prufer_encode_pointer_linear(const uint32_t *parent,
                                             size_t vertex_count,
                                             uint32_t *code, uint32_t *degree) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    degree[i] = 1u;
  }

  for (size_t i = 0u; i + 1u < vertex_count; ++i) {
    degree[parent[i]] += 1u;
  }

  uint32_t pointer = 0u;

  while (pointer < vertex_count && degree[pointer] != 1u) {
    pointer += 1u;
  }

  uint32_t leaf = pointer;
  uint32_t sum = 0u;

  for (size_t step = 0u; step + 2u < vertex_count; ++step) {
    uint32_t next_vertex = parent[leaf];
    code[step] = next_vertex;
    sum += next_vertex;
    degree[next_vertex] -= 1u;

    if (degree[next_vertex] == 1u && next_vertex < pointer) {
      leaf = next_vertex;
    } else {
      pointer += 1u;

      while (pointer < vertex_count && degree[pointer] != 1u) {
        pointer += 1u;
      }

      leaf = pointer;
    }
  }

  return sum;
}

/*
 * Builds the Prufer code from a parent array, finding each leaf with a linear
 * scan. Writes the code to code and returns the sum of its values.
 */
static uint32_t prufer_encode_parent_only(const uint32_t *parent,
                                          size_t vertex_count, uint32_t *code,
                                          uint32_t *degree) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    degree[i] = 1u;
  }

  for (size_t i = 0u; i + 1u < vertex_count; ++i) {
    degree[parent[i]] += 1u;
  }

  uint32_t sum = 0u;

  for (size_t step = 0u; step + 2u < vertex_count; ++step) {
    uint32_t leaf = 0u;

    while (leaf < vertex_count && degree[leaf] != 1u) {
      leaf += 1u;
    }

    uint32_t parent_vertex = parent[leaf];
    degree[leaf] = 0u;
    degree[parent_vertex] -= 1u;
    code[step] = parent_vertex;
    sum += parent_vertex;
  }

  return sum;
}

/*
 * Fills degree with each vertex's degree implied by the code.
 * Returns the largest degree.
 */
static uint32_t prufer_decode_degree_counts(const uint32_t *code,
                                            size_t vertex_count,
                                            uint32_t *degree) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    degree[i] = 1u;
  }

  for (size_t i = 0u; i + 2u < vertex_count; ++i) {
    degree[code[i]] += 1u;
  }

  uint32_t max_degree = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    if (degree[i] > max_degree) {
      max_degree = degree[i];
    }
  }

  return max_degree;
}

/*
 * Decodes the Prufer code into tree edges, finding each leaf with a linear
 * scan. Writes the edges to out_edge_from and out_edge_to and returns the sum
 * of the last edge's endpoints.
 */
static uint32_t prufer_decode_linear_scan(const uint32_t *code,
                                          size_t vertex_count,
                                          uint32_t *out_edge_from,
                                          uint32_t *out_edge_to,
                                          uint32_t *degree) {
  prufer_decode_degree_counts(code, vertex_count, degree);

  size_t edge_index = 0u;

  for (size_t i = 0u; i + 2u < vertex_count; ++i) {
    uint32_t leaf = 0u;

    while (leaf < vertex_count && degree[leaf] != 1u) {
      leaf += 1u;
    }

    out_edge_from[edge_index] = leaf;
    out_edge_to[edge_index] = code[i];
    edge_index += 1u;
    degree[leaf] -= 1u;
    degree[code[i]] -= 1u;
  }

  uint32_t first = (uint32_t)vertex_count;
  uint32_t second = (uint32_t)vertex_count;

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (degree[i] == 1u) {
      if (first == vertex_count) {
        first = i;
      } else {
        second = i;
      }
    }
  }

  out_edge_from[edge_index] = first;
  out_edge_to[edge_index] = second;
  return first + second;
}

/*
 * Decodes the Prufer code into tree edges, finding each leaf with a min heap.
 * Writes the edges to out_edge_from and out_edge_to and returns the sum of the
 * last edge's endpoints.
 */
static uint32_t prufer_decode_min_heap(const uint32_t *code,
                                       size_t vertex_count,
                                       uint32_t *out_edge_from,
                                       uint32_t *out_edge_to, uint32_t *degree,
                                       uint32_t *heap) {
  prufer_decode_degree_counts(code, vertex_count, degree);

  size_t heap_size = 0u;

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (degree[i] == 1u) {
      min_heap_push(heap, &heap_size, i);
    }
  }

  size_t edge_index = 0u;

  for (size_t i = 0u; i + 2u < vertex_count; ++i) {
    uint32_t leaf = min_heap_pop(heap, &heap_size);
    out_edge_from[edge_index] = leaf;
    out_edge_to[edge_index] = code[i];
    edge_index += 1u;
    degree[leaf] -= 1u;
    degree[code[i]] -= 1u;

    if (degree[code[i]] == 1u) {
      min_heap_push(heap, &heap_size, code[i]);
    }
  }

  uint32_t final_first = min_heap_pop(heap, &heap_size);
  uint32_t final_second = min_heap_pop(heap, &heap_size);
  out_edge_from[edge_index] = final_first;
  out_edge_to[edge_index] = final_second;
  return final_first + final_second;
}

/*
 * Decodes the Prufer code into tree edges, walking the leaf pointer forward
 * through the vertices. Writes the edges to out_edge_from and out_edge_to and
 * returns the sum of the last edge's endpoints.
 */
static uint32_t prufer_decode_pointer_linear(const uint32_t *code,
                                             size_t vertex_count,
                                             uint32_t *out_edge_from,
                                             uint32_t *out_edge_to,
                                             uint32_t *degree) {
  prufer_decode_degree_counts(code, vertex_count, degree);

  uint32_t pointer = 0u;

  while (pointer < vertex_count && degree[pointer] != 1u) {
    pointer += 1u;
  }

  uint32_t leaf = pointer;
  size_t edge_index = 0u;

  for (size_t i = 0u; i + 2u < vertex_count; ++i) {
    uint32_t code_vertex = code[i];
    out_edge_from[edge_index] = leaf;
    out_edge_to[edge_index] = code_vertex;
    edge_index += 1u;
    degree[code_vertex] -= 1u;

    if (degree[code_vertex] == 1u && code_vertex < pointer) {
      leaf = code_vertex;
    } else {
      pointer += 1u;

      while (pointer < vertex_count && degree[pointer] != 1u) {
        pointer += 1u;
      }

      leaf = pointer;
    }
  }

  out_edge_from[edge_index] = leaf;
  out_edge_to[edge_index] = (uint32_t)(vertex_count - 1u);
  return leaf + (uint32_t)(vertex_count - 1u);
}

/*
 * Checks that every code value names a vertex in range.
 * Returns 1 if the code is valid, or 0 if it is not.
 */
static uint32_t prufer_validate_code(const uint32_t *code,
                                     size_t vertex_count) {
  if (vertex_count < 2u) {
    return 0u;
  }

  for (size_t i = 0u; i + 2u < vertex_count; ++i) {
    if (code[i] >= vertex_count) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Sets parent to each vertex's parent when the tree is rooted at root, using an
 * explicit stack. Returns the sum of the parent vertices.
 */
static uint32_t prufer_parent_from_adjacency(const uint32_t *adjacency,
                                             const uint32_t *offsets,
                                             size_t vertex_count, uint32_t root,
                                             uint32_t *parent,
                                             uint32_t *stack) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    parent[i] = (uint32_t)vertex_count;
  }

  size_t top = 0u;
  parent[root] = root;
  stack[top++] = root;

  uint32_t sum = 0u;

  while (top > 0u) {
    uint32_t vertex = stack[--top];

    for (uint32_t adjacency_index = offsets[vertex];
         adjacency_index < offsets[vertex + 1u]; ++adjacency_index) {
      uint32_t neighbor = adjacency[adjacency_index];

      if (parent[neighbor] == vertex_count) {
        parent[neighbor] = vertex;
        sum += vertex;
        stack[top++] = neighbor;
      }
    }
  }

  return sum;
}

/*
 * Hashes each edge by its endpoints, ignoring their order.
 * Returns the XOR of all edge hashes.
 */
static uint32_t prufer_edge_hash_check(const uint32_t *edge_from,
                                       const uint32_t *edge_to,
                                       size_t vertex_count) {
  uint32_t hash = 0u;

  for (size_t i = 0u; i + 1u < vertex_count; ++i) {
    uint32_t smaller_vertex =
        (edge_from[i] < edge_to[i]) ? edge_from[i] : edge_to[i];
    uint32_t larger_vertex =
        (edge_from[i] < edge_to[i]) ? edge_to[i] : edge_from[i];
    hash ^= (smaller_vertex * 31u + larger_vertex * 17u + 7u);
  }

  return hash;
}

/*
 * Packs the code values into packed_bytes using just enough bits per value to
 * name a vertex. Returns the number of bytes used, or 0 if packed_capacity is
 * too small.
 */
size_t prufer_pack_code_into_bytes(const uint32_t *code, size_t code_length,
                                   size_t vertex_count, uint8_t *packed_bytes,
                                   size_t packed_capacity) {
  uint32_t bit_width = 0u;

  while (bit_width < 32u && ((uint32_t)1u << bit_width) < vertex_count) {
    ++bit_width;
  }

  size_t total_bits = code_length * bit_width;
  size_t byte_count = (total_bits + 7u) / 8u;

  if (byte_count > packed_capacity) {
    return 0u;
  }

  for (size_t byte_index = 0u; byte_index < byte_count; ++byte_index) {
    packed_bytes[byte_index] = 0u;
  }

  size_t bit_position = 0u;

  for (size_t value_index = 0u; value_index < code_length; ++value_index) {
    for (uint32_t bit_index = 0u; bit_index < bit_width; ++bit_index) {
      uint32_t bit_value = (code[value_index] >> bit_index) & 1u;

      if (bit_value != 0u) {
        packed_bytes[bit_position / 8u] |= (uint8_t)(1u << (bit_position % 8u));
      }

      ++bit_position;
    }
  }

  return byte_count;
}

/*
 * Builds a seeded tree, runs every Prufer encode and decode variant on it, and
 * combines the results. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  enum { VERTEX_COUNT = 16 };

  uint32_t seed = (uint32_t)argc;
  uint32_t first_char = (argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u;

  uint32_t edge_from[VERTEX_COUNT - 1];
  uint32_t edge_to[VERTEX_COUNT - 1];
  uint32_t out_edge_from[VERTEX_COUNT - 1];
  uint32_t out_edge_to[VERTEX_COUNT - 1];
  uint32_t code[VERTEX_COUNT - 2];
  uint32_t degree[VERTEX_COUNT];
  uint32_t heap[VERTEX_COUNT];
  uint32_t parent[VERTEX_COUNT];
  uint32_t stack[VERTEX_COUNT];
  uint32_t offsets[VERTEX_COUNT + 1];
  uint32_t adjacency[2 * (VERTEX_COUNT - 1)];
  uint32_t cursor[VERTEX_COUNT];

  for (uint32_t i = 0u; i < VERTEX_COUNT - 1u; ++i) {
    edge_from[i] = i;
    edge_to[i] =
        (i + 1u < VERTEX_COUNT)
            ? (i + 1u + ((i + seed + first_char) % (VERTEX_COUNT - 1u - i)))
            : (VERTEX_COUNT - 1u);

    if (edge_to[i] >= VERTEX_COUNT) {
      edge_to[i] = VERTEX_COUNT - 1u;
    }
  }

  prufer_build_degrees(edge_from, edge_to, VERTEX_COUNT, degree);
  offsets[0] = 0u;

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    cursor[i] = offsets[i];
    offsets[i + 1u] = offsets[i] + degree[i];
  }

  for (size_t i = 0u; i + 1u < VERTEX_COUNT; ++i) {
    adjacency[cursor[edge_from[i]]++] = edge_to[i];
    adjacency[cursor[edge_to[i]]++] = edge_from[i];
  }

  uint32_t checksum = 0u;

  checksum += prufer_parent_from_adjacency(adjacency, offsets, VERTEX_COUNT,
                                           VERTEX_COUNT - 1u, parent, stack);
  checksum +=
      prufer_encode_linear_scan(edge_from, edge_to, VERTEX_COUNT, code, degree);
  checksum += prufer_encode_min_heap(adjacency, offsets, VERTEX_COUNT, code,
                                     degree, heap);
  checksum += prufer_encode_pointer_linear(parent, VERTEX_COUNT, code, degree);
  checksum += prufer_encode_parent_only(parent, VERTEX_COUNT, code, degree);
  checksum += prufer_validate_code(code, VERTEX_COUNT);
  checksum += prufer_decode_degree_counts(code, VERTEX_COUNT, degree);
  checksum += prufer_decode_linear_scan(code, VERTEX_COUNT, out_edge_from,
                                        out_edge_to, degree);
  checksum += prufer_decode_min_heap(code, VERTEX_COUNT, out_edge_from,
                                     out_edge_to, degree, heap);
  checksum += prufer_decode_pointer_linear(code, VERTEX_COUNT, out_edge_from,
                                           out_edge_to, degree);
  checksum += prufer_edge_hash_check(edge_from, edge_to, VERTEX_COUNT);
  checksum += prufer_edge_hash_check(out_edge_from, out_edge_to, VERTEX_COUNT);
  checksum += (first_char == 0u) ? 1u : 0u;

  uint8_t packed_code_bytes[8] = {0};
  size_t packed_code_length =
      prufer_pack_code_into_bytes(code, VERTEX_COUNT - 2u, VERTEX_COUNT,
                                  packed_code_bytes, sizeof(packed_code_bytes));

  return (int)((checksum ^ (uint32_t)packed_code_length) & 0x7fu);
}
