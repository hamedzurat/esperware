// @esw loop array enum struct
#include <stddef.h>
#include <stdint.h>

#define ENTRY_BASE_INDEX 5u
#define ENTRY_INDEX_SPAN 12u
#define BOUND_BASE_STEPS 16u
#define BOUND_STEP_SPAN 48u
#define INITIAL_POWER_DEMO 4u
#define MU_WEIGHT 3u
#define LAMBDA_WEIGHT 5u
#define ACYCLIC_WEIGHT 3u
#define LINEAR_MULTIPLIER 17u
#define LINEAR_INCREMENT 11u
#define LINEAR_MODULUS 97u
#define QUADRATIC_CONSTANT 3u
#define QUADRATIC_MODULUS 101u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t mu;
  uint32_t lambda;
} BrentResult;

typedef struct BrentNode {
  uint32_t value;
  struct BrentNode *next;
} BrentNode;

/*
 * Returns 1 if the functional graph from start reaches a cycle, otherwise 0.
 */
static uint32_t brent_array_detect(const uint32_t *next, size_t node_count,
                                   uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = start;
  uint32_t hare = next[start];

  while (hare < node_count && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = next[hare];
    lambda += 1u;
  }

  return (hare < node_count) ? 1u : 0u;
}

/*
 * Returns the cycle length lambda reached from start, or 0 if no cycle is
 * found.
 */
static uint32_t brent_array_lambda(const uint32_t *next, size_t node_count,
                                   uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = start;
  uint32_t hare = next[start];

  while (hare < node_count && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = next[hare];
    lambda += 1u;
  }

  return (hare < node_count) ? lambda : 0u;
}

/*
 * Returns the tail length mu reached from start, or node_count if there is no
 * cycle.
 */
static uint32_t brent_array_mu(const uint32_t *next, size_t node_count,
                               uint32_t start) {
  uint32_t lambda = brent_array_lambda(next, node_count, start);

  if (lambda == 0u) {
    return (uint32_t)node_count;
  }

  uint32_t tortoise = start;
  uint32_t hare = start;

  for (uint32_t i = 0u; i < lambda; ++i) {
    hare = next[hare];
  }

  uint32_t mu = 0u;
  while (tortoise != hare) {
    tortoise = next[tortoise];
    hare = next[hare];
    mu += 1u;
  }

  return mu;
}

/*
 * Returns both mu and lambda reached from start, or {node_count, 0} if there is
 * no cycle.
 */
static BrentResult brent_array_info(const uint32_t *next, size_t node_count,
                                    uint32_t start) {
  BrentResult result = {(uint32_t)node_count, 0u};
  uint32_t lambda = brent_array_lambda(next, node_count, start);

  if (lambda == 0u) {
    return result;
  }

  uint32_t tortoise = start;
  uint32_t hare = start;

  for (uint32_t i = 0u; i < lambda; ++i) {
    hare = next[hare];
  }

  uint32_t mu = 0u;
  while (tortoise != hare) {
    tortoise = next[tortoise];
    hare = next[hare];
    mu += 1u;
  }

  result.mu = mu;
  result.lambda = lambda;
  return result;
}

/*
 * Returns the first node of the cycle reached from start, or node_count if
 * there is no cycle.
 */
static uint32_t brent_array_entry(const uint32_t *next, size_t node_count,
                                  uint32_t start) {
  uint32_t lambda = brent_array_lambda(next, node_count, start);

  if (lambda == 0u) {
    return (uint32_t)node_count;
  }

  uint32_t tortoise = start;
  uint32_t hare = start;

  for (uint32_t i = 0u; i < lambda; ++i) {
    hare = next[hare];
  }

  while (tortoise != hare) {
    tortoise = next[tortoise];
    hare = next[hare];
  }

  return tortoise;
}

/*
 * Returns the cycle length lambda found within max_steps steps, or 0 if none is
 * found.
 */
static uint32_t brent_array_bounded(const uint32_t *next, size_t node_count,
                                    uint32_t start, uint32_t max_steps) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = start;
  uint32_t hare = next[start];

  for (uint32_t step = 0u; step < max_steps; ++step) {
    if (hare >= node_count) {
      return 0u;
    }
    if (tortoise == hare) {
      return lambda;
    }
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = next[hare];
    lambda += 1u;
  }

  return 0u;
}

/*
 * Returns the cycle length lambda, starting the power window at initial_power.
 * Returns 0 if no cycle is found.
 */
static uint32_t brent_array_initial_power(const uint32_t *next,
                                          size_t node_count, uint32_t start,
                                          uint32_t initial_power) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t power = (initial_power > 0u) ? initial_power : 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = start;
  uint32_t hare = next[start];

  while (hare < node_count && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = next[hare];
    lambda += 1u;
  }

  return (hare < node_count) ? lambda : 0u;
}

/*
 * Returns 1 if the linked list starting at head contains a cycle, otherwise 0.
 */
static uint32_t brent_linked_detect(const BrentNode *head) {
  if (head == NULL) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  const BrentNode *tortoise = head;
  const BrentNode *hare = head->next;

  while (hare != NULL && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = hare->next;
    lambda += 1u;
  }

  return (hare != NULL) ? 1u : 0u;
}

/*
 * Returns the cycle length lambda of the linked list starting at head, or 0 if
 * there is no cycle.
 */
static uint32_t brent_linked_lambda(const BrentNode *head) {
  if (head == NULL) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  const BrentNode *tortoise = head;
  const BrentNode *hare = head->next;

  while (hare != NULL && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = hare->next;
    lambda += 1u;
  }

  return (hare != NULL) ? lambda : 0u;
}

/*
 * Returns the cycle length of the linear congruential sequence x = (multiplier
 * * x + increment) mod modulus. Returns 0 if modulus is 0.
 */
static uint32_t brent_linear_congruential_lambda(uint32_t seed,
                                                 uint32_t multiplier,
                                                 uint32_t increment,
                                                 uint32_t modulus) {
  if (modulus == 0u) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = seed % modulus;
  uint32_t hare =
      (uint32_t)(((uint64_t)multiplier * tortoise + increment) % modulus);

  while (tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = (uint32_t)(((uint64_t)multiplier * hare + increment) % modulus);
    lambda += 1u;
  }

  return lambda;
}

/*
 * Returns the tail length mu plus the cycle length lambda of the quadratic map
 * x = x * x + constant mod modulus. Returns 0 if modulus is 0.
 */
static uint32_t brent_quadratic_modulus_info(uint32_t seed,
                                             uint32_t additive_constant,
                                             uint32_t modulus) {
  if (modulus == 0u) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = seed % modulus;
  uint32_t hare =
      (uint32_t)(((uint64_t)tortoise * tortoise + additive_constant) % modulus);

  while (tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = (uint32_t)(((uint64_t)hare * hare + additive_constant) % modulus);
    lambda += 1u;
  }

  tortoise = seed % modulus;
  hare = tortoise;

  for (uint32_t i = 0u; i < lambda; ++i) {
    hare = (uint32_t)(((uint64_t)hare * hare + additive_constant) % modulus);
  }

  uint32_t mu = 0u;
  while (tortoise != hare) {
    tortoise = (uint32_t)(((uint64_t)tortoise * tortoise + additive_constant) %
                          modulus);
    hare = (uint32_t)(((uint64_t)hare * hare + additive_constant) % modulus);
    mu += 1u;
  }

  return mu + lambda;
}

/*
 * Returns the cycle length lambda, advancing the hare twice per step when the
 * window allows. Returns 0 if no cycle is found.
 */
static uint32_t brent_array_unrolled_lambda(const uint32_t *next,
                                            size_t node_count, uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t power = 1u;
  uint32_t lambda = 1u;
  uint32_t tortoise = start;
  uint32_t hare = next[start];

  while (hare < node_count && tortoise != hare) {
    if (power == lambda) {
      tortoise = hare;
      power <<= 1u;
      lambda = 0u;
    }
    hare = next[hare];
    lambda += 1u;
    if (hare < node_count && tortoise != hare && lambda < power) {
      hare = next[hare];
      lambda += 1u;
    }
  }

  return (hare < node_count) ? lambda : 0u;
}

int main(int argc, char **argv) {
  enum { NODE_COUNT = 32 };

  uint32_t seed = (uint32_t)argc;
  uint32_t first_character = (argc > 0 && argv != NULL && argv[0] != NULL)
                                 ? (uint32_t)(unsigned char)argv[0][0]
                                 : 0u;
  uint32_t cyclic_next_nodes[NODE_COUNT];
  uint32_t acyclic_next_nodes[NODE_COUNT];
  BrentNode nodes[NODE_COUNT];
  uint32_t entry_target =
      ENTRY_BASE_INDEX + (first_character % ENTRY_INDEX_SPAN);

  for (uint32_t i = 0u; i < NODE_COUNT; ++i) {
    cyclic_next_nodes[i] = (i + 1u < NODE_COUNT) ? (i + 1u) : entry_target;
    acyclic_next_nodes[i] =
        (i + 1u < NODE_COUNT) ? (i + 1u) : (uint32_t)NODE_COUNT;
    nodes[i].value = i ^ seed;
    nodes[i].next =
        (i + 1u < NODE_COUNT) ? &nodes[i + 1u] : &nodes[entry_target];
  }

  BrentResult result = brent_array_info(cyclic_next_nodes, NODE_COUNT, 0u);
  uint32_t accumulator = 0u;
  accumulator += brent_array_detect(cyclic_next_nodes, NODE_COUNT, 0u);
  accumulator +=
      brent_array_detect(acyclic_next_nodes, NODE_COUNT, 0u) * ACYCLIC_WEIGHT;
  accumulator += brent_array_lambda(cyclic_next_nodes, NODE_COUNT, 0u);
  accumulator += brent_array_mu(cyclic_next_nodes, NODE_COUNT, 0u);
  accumulator += result.mu * MU_WEIGHT + result.lambda * LAMBDA_WEIGHT;
  accumulator += brent_array_entry(cyclic_next_nodes, NODE_COUNT, 0u);
  accumulator +=
      brent_array_bounded(cyclic_next_nodes, NODE_COUNT, 0u,
                          BOUND_BASE_STEPS + (seed % BOUND_STEP_SPAN));
  accumulator += brent_array_initial_power(cyclic_next_nodes, NODE_COUNT, 0u,
                                           INITIAL_POWER_DEMO);
  accumulator += brent_linked_detect(&nodes[0]);
  accumulator += brent_linked_lambda(&nodes[0]);
  accumulator += brent_linear_congruential_lambda(
      seed + first_character, LINEAR_MULTIPLIER, LINEAR_INCREMENT,
      LINEAR_MODULUS);
  accumulator += brent_quadratic_modulus_info(
      seed + first_character, QUADRATIC_CONSTANT, QUADRATIC_MODULUS);
  accumulator += brent_array_unrolled_lambda(cyclic_next_nodes, NODE_COUNT, 0u);
  accumulator += (first_character == 0u) ? 1u : 0u;

  return (int)(accumulator & EXIT_CODE_MASK);
}
