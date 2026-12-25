// @esw loop signed array char struct
#include <stdint.h>

#define MAX_ELEMENT_COUNT 64
#define FIRST_ELEMENT_STRIDE 11u
#define SECOND_ELEMENT_STRIDE 23u
#define SECOND_ELEMENT_OFFSET 7u
#define OPERATION_COUNT 48u
#define EXIT_CODE_MASK 0x7fu

typedef struct UnionFind {
  uint32_t parent[MAX_ELEMENT_COUNT];
  uint32_t rank[MAX_ELEMENT_COUNT];
} UnionFind;

/*
 * Makes every element its own set, up to MAX_ELEMENT_COUNT elements.
 */
void initialize_union_find(UnionFind *union_find, uint32_t element_count) {
  uint32_t initialized_count =
      element_count < MAX_ELEMENT_COUNT ? element_count : MAX_ELEMENT_COUNT;

  for (uint32_t i = 0u; i < initialized_count; ++i) {
    union_find->parent[i] = i;
    union_find->rank[i] = 0u;
  }
}

/*
 * Finds the root of the element's set, halving the path as it goes.
 * Returns the root element.
 */
uint32_t find_root_with_path_halving(UnionFind *union_find, uint32_t element) {
  while (union_find->parent[element] != element) {
    union_find->parent[element] =
        union_find->parent[union_find->parent[element]];
    element = union_find->parent[element];
  }

  return element;
}

/*
 * Finds the root of the element's set, compressing the whole path recursively.
 * Returns the root element.
 */
uint32_t find_root_with_recursive_compression(UnionFind *union_find,
                                              uint32_t element) {
  if (union_find->parent[element] != element) {
    union_find->parent[element] = find_root_with_recursive_compression(
        union_find, union_find->parent[element]);
  }

  return union_find->parent[element];
}

/*
 * Merges the sets containing the two elements, joining the shallower root under
 * the deeper one. Returns 1 if two different sets were merged, otherwise 0.
 */
int unite_disjoint_sets(UnionFind *union_find, uint32_t first_element,
                        uint32_t second_element) {
  uint32_t first_root = find_root_with_path_halving(union_find, first_element);
  uint32_t second_root =
      find_root_with_path_halving(union_find, second_element);

  if (first_root == second_root) {
    return 0;
  }

  if (union_find->rank[first_root] < union_find->rank[second_root]) {
    union_find->parent[first_root] = second_root;
  } else if (union_find->rank[first_root] > union_find->rank[second_root]) {
    union_find->parent[second_root] = first_root;
  } else {
    union_find->parent[second_root] = first_root;
    union_find->rank[first_root] += 1u;
  }

  return 1;
}

/*
 * Counts the disjoint sets among the first elements, up to MAX_ELEMENT_COUNT.
 * Returns the number of sets.
 */
uint32_t count_connected_components(UnionFind *union_find,
                                    uint32_t element_count) {
  uint32_t counted_count =
      element_count < MAX_ELEMENT_COUNT ? element_count : MAX_ELEMENT_COUNT;
  uint32_t root_count = 0u;

  for (uint32_t i = 0u; i < counted_count; ++i) {
    if (find_root_with_recursive_compression(union_find, i) == i) {
      root_count += 1u;
    }
  }

  return root_count;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  UnionFind union_find;

  initialize_union_find(&union_find, MAX_ELEMENT_COUNT);

  int merge_count = 0;

  for (uint32_t i = 0u; i < OPERATION_COUNT; ++i) {
    uint32_t first_element =
        (i * FIRST_ELEMENT_STRIDE + seed) % MAX_ELEMENT_COUNT;
    uint32_t second_element =
        (i * SECOND_ELEMENT_STRIDE + seed + SECOND_ELEMENT_OFFSET) %
        MAX_ELEMENT_COUNT;

    merge_count +=
        unite_disjoint_sets(&union_find, first_element, second_element);
  }

  uint32_t component_count =
      count_connected_components(&union_find, MAX_ELEMENT_COUNT);
  uint32_t representative =
      find_root_with_path_halving(&union_find, seed % MAX_ELEMENT_COUNT);
  uint32_t result = (uint32_t)merge_count + component_count + representative;

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
