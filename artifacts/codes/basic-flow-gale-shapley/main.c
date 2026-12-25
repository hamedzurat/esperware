// @esw loop array char enum
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_PARTICIPANTS 32
#define QUEUE_CAPACITY 64
#define QUEUE_INDEX_MASK 63u
#define MAX_HOSPITALS 16u
#define MAX_ENROLLED_PER_HOSPITAL 16u
#define EXIT_CODE_MASK 0x7fu

/*
 * Fills the rank matrix so that rank_matrix[row][preference[row][position]]
 * equals position.
 */
static void gale_shapley_build_rank_matrix(const uint32_t *preference,
                                           uint32_t participant_count,
                                           uint32_t *rank_matrix) {
  for (uint32_t row = 0u; row < participant_count; ++row) {
    for (uint32_t position = 0u; position < participant_count; ++position) {
      rank_matrix[(size_t)row * participant_count +
                  preference[(size_t)row * participant_count + position]] =
          position;
    }
  }
}

/*
 * Runs proposer-optimal Gale-Shapley with a FIFO queue of free proposers.
 * Returns the number of proposals made.
 */
static uint32_t gale_shapley_proposer_optimal_queue(
    const uint32_t *proposer_preference, const uint32_t *receiver_rank,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  uint32_t next_proposal_index[MAX_PARTICIPANTS] = {0};
  uint32_t queue[QUEUE_CAPACITY];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t proposals = 0u;

  for (uint32_t i = 0u; i < participant_count; ++i) {
    proposer_matches[i] = UINT32_MAX;
    receiver_matches[i] = UINT32_MAX;
    queue[tail++] = i;
  }

  while (head < tail) {
    uint32_t proposer = queue[head++ & QUEUE_INDEX_MASK];
    uint32_t receiver =
        proposer_preference[(size_t)proposer * participant_count +
                            next_proposal_index[proposer]++];

    ++proposals;

    uint32_t current_proposer = receiver_matches[receiver];

    if (current_proposer == UINT32_MAX) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
    } else if (receiver_rank[(size_t)receiver * participant_count + proposer] <
               receiver_rank[(size_t)receiver * participant_count +
                             current_proposer]) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      proposer_matches[current_proposer] = UINT32_MAX;
      queue[tail++ & QUEUE_INDEX_MASK] = current_proposer;
    } else {
      queue[tail++ & QUEUE_INDEX_MASK] = proposer;
    }
  }

  return proposals;
}

/*
 * Runs proposer-optimal Gale-Shapley with a LIFO stack of free proposers.
 * Returns the number of proposals made.
 */
static uint32_t gale_shapley_proposer_optimal_stack(
    const uint32_t *proposer_preference, const uint32_t *receiver_rank,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  uint32_t next_proposal_index[MAX_PARTICIPANTS] = {0};
  uint32_t stack[MAX_PARTICIPANTS];
  uint32_t stack_top = 0u;
  uint32_t proposals = 0u;

  for (uint32_t i = 0u; i < participant_count; ++i) {
    proposer_matches[i] = UINT32_MAX;
    receiver_matches[i] = UINT32_MAX;
    stack[stack_top++] = participant_count - 1u - i;
  }

  while (stack_top > 0u) {
    uint32_t proposer = stack[--stack_top];
    uint32_t receiver =
        proposer_preference[(size_t)proposer * participant_count +
                            next_proposal_index[proposer]++];

    ++proposals;

    uint32_t current_proposer = receiver_matches[receiver];

    if (current_proposer == UINT32_MAX) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
    } else if (receiver_rank[(size_t)receiver * participant_count + proposer] <
               receiver_rank[(size_t)receiver * participant_count +
                             current_proposer]) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      proposer_matches[current_proposer] = UINT32_MAX;
      stack[stack_top++] = current_proposer;
    } else {
      stack[stack_top++] = proposer;
    }
  }

  return proposals;
}

/*
 * Runs proposer-optimal Gale-Shapley by rescanning for the first free proposer
 * each step. Returns the number of proposals made.
 */
static uint32_t gale_shapley_proposer_optimal_scan(
    const uint32_t *proposer_preference, const uint32_t *receiver_rank,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  uint32_t next_proposal_index[MAX_PARTICIPANTS] = {0};
  uint32_t proposals = 0u;

  for (uint32_t i = 0u; i < participant_count; ++i) {
    proposer_matches[i] = UINT32_MAX;
    receiver_matches[i] = UINT32_MAX;
  }

  while (true) {
    uint32_t proposer = 0u;

    while (proposer < participant_count &&
           proposer_matches[proposer] != UINT32_MAX) {
      ++proposer;
    }

    if (proposer == participant_count) {
      break;
    }

    uint32_t receiver =
        proposer_preference[(size_t)proposer * participant_count +
                            next_proposal_index[proposer]++];

    ++proposals;

    uint32_t current_proposer = receiver_matches[receiver];

    if (current_proposer == UINT32_MAX) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
    } else if (receiver_rank[(size_t)receiver * participant_count + proposer] <
               receiver_rank[(size_t)receiver * participant_count +
                             current_proposer]) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      proposer_matches[current_proposer] = UINT32_MAX;
    }
  }

  return proposals;
}

/*
 * Runs receiver-optimal Gale-Shapley by swapping the roles of proposers and
 * receivers. Returns the number of proposals made.
 */
static uint32_t gale_shapley_receiver_optimal_queue(
    const uint32_t *receiver_rank, const uint32_t *receiver_preference,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  return gale_shapley_proposer_optimal_queue(
      receiver_preference, receiver_rank, participant_count, receiver_matches,
      proposer_matches);
}

/*
 * Finds the position of target in a preference row by linear search.
 * Returns the position, or participant_count if target is not present.
 */
static uint32_t gale_shapley_rank_by_linear_scan(const uint32_t *preference_row,
                                                 uint32_t participant_count,
                                                 uint32_t target) {
  for (uint32_t position = 0u; position < participant_count; ++position) {
    if (preference_row[position] == target) {
      return position;
    }
  }

  return participant_count;
}

/*
 * Runs proposer-optimal Gale-Shapley, ranking candidates by linear search in
 * the preference lists. Returns the number of proposals made.
 */
static uint32_t gale_shapley_proposer_linear_preference(
    const uint32_t *proposer_preference, const uint32_t *receiver_preference,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  uint32_t next_proposal_index[MAX_PARTICIPANTS] = {0};
  uint32_t queue[QUEUE_CAPACITY];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t proposals = 0u;

  for (uint32_t i = 0u; i < participant_count; ++i) {
    proposer_matches[i] = UINT32_MAX;
    receiver_matches[i] = UINT32_MAX;
    queue[tail++] = i;
  }

  while (head < tail) {
    uint32_t proposer = queue[head++ & QUEUE_INDEX_MASK];
    uint32_t receiver =
        proposer_preference[(size_t)proposer * participant_count +
                            next_proposal_index[proposer]++];

    ++proposals;

    uint32_t current_proposer = receiver_matches[receiver];

    if (current_proposer == UINT32_MAX) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      continue;
    }

    uint32_t proposer_rank = gale_shapley_rank_by_linear_scan(
        &receiver_preference[(size_t)receiver * participant_count],
        participant_count, proposer);
    uint32_t current_proposer_rank = gale_shapley_rank_by_linear_scan(
        &receiver_preference[(size_t)receiver * participant_count],
        participant_count, current_proposer);

    if (proposer_rank < current_proposer_rank) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      proposer_matches[current_proposer] = UINT32_MAX;
      queue[tail++ & QUEUE_INDEX_MASK] = current_proposer;
    } else {
      queue[tail++ & QUEUE_INDEX_MASK] = proposer;
    }
  }

  return proposals;
}

/*
 * Runs proposer-optimal Gale-Shapley tracking free proposers as bits in a mask.
 * Returns the number of proposals made.
 */
static uint32_t gale_shapley_proposer_bitset_free(
    const uint32_t *proposer_preference, const uint32_t *receiver_rank,
    uint32_t participant_count, uint32_t *proposer_matches,
    uint32_t *receiver_matches) {
  uint32_t next_proposal_index[MAX_PARTICIPANTS] = {0};
  uint32_t proposals = 0u;
  uint64_t free_mask = (participant_count == 64u)
                           ? UINT64_MAX
                           : (((uint64_t)1u << participant_count) - 1u);

  for (uint32_t i = 0u; i < participant_count; ++i) {
    proposer_matches[i] = UINT32_MAX;
    receiver_matches[i] = UINT32_MAX;
  }

  while (free_mask != 0u) {
    uint32_t proposer = 0u;

    while (((free_mask >> proposer) & 1u) == 0u) {
      ++proposer;
    }

    uint32_t receiver =
        proposer_preference[(size_t)proposer * participant_count +
                            next_proposal_index[proposer]++];

    ++proposals;

    uint32_t current_proposer = receiver_matches[receiver];

    if (current_proposer == UINT32_MAX) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      free_mask &= ~((uint64_t)1u << proposer);
    } else if (receiver_rank[(size_t)receiver * participant_count + proposer] <
               receiver_rank[(size_t)receiver * participant_count +
                             current_proposer]) {
      receiver_matches[receiver] = proposer;
      proposer_matches[proposer] = receiver;
      proposer_matches[current_proposer] = UINT32_MAX;
      free_mask = (free_mask & ~((uint64_t)1u << proposer)) |
                  ((uint64_t)1u << current_proposer);
    }
  }

  return proposals;
}

/*
 * Counts blocking pairs using the rank matrices.
 * Returns the number of blocking pairs.
 */
static uint32_t gale_shapley_check_stability_matrix(
    const uint32_t *proposer_rank, const uint32_t *receiver_rank,
    uint32_t participant_count, const uint32_t *proposer_matches,
    const uint32_t *receiver_matches) {
  uint32_t blocking_count = 0u;

  for (uint32_t proposer = 0u; proposer < participant_count; ++proposer) {
    uint32_t matched_receiver = proposer_matches[proposer];
    uint32_t matched_rank =
        proposer_rank[(size_t)proposer * participant_count + matched_receiver];

    for (uint32_t receiver = 0u; receiver < participant_count; ++receiver) {
      if (receiver == matched_receiver) {
        continue;
      }

      uint32_t matched_proposer = receiver_matches[receiver];

      if (proposer_rank[(size_t)proposer * participant_count + receiver] <
              matched_rank &&
          receiver_rank[(size_t)receiver * participant_count + proposer] <
              receiver_rank[(size_t)receiver * participant_count +
                            matched_proposer]) {
        ++blocking_count;
      }
    }
  }

  return blocking_count;
}

/*
 * Counts blocking pairs by searching the preference lists linearly.
 * Returns the number of blocking pairs.
 */
static uint32_t gale_shapley_check_stability_linear(
    const uint32_t *proposer_preference, const uint32_t *receiver_preference,
    uint32_t participant_count, const uint32_t *proposer_matches,
    const uint32_t *receiver_matches) {
  uint32_t blocking_count = 0u;

  for (uint32_t proposer = 0u; proposer < participant_count; ++proposer) {
    uint32_t matched_rank = gale_shapley_rank_by_linear_scan(
        &proposer_preference[(size_t)proposer * participant_count],
        participant_count, proposer_matches[proposer]);

    for (uint32_t position = 0u; position < matched_rank; ++position) {
      uint32_t receiver =
          proposer_preference[(size_t)proposer * participant_count + position];
      uint32_t proposer_rank = gale_shapley_rank_by_linear_scan(
          &receiver_preference[(size_t)receiver * participant_count],
          participant_count, proposer);
      uint32_t current_proposer_rank = gale_shapley_rank_by_linear_scan(
          &receiver_preference[(size_t)receiver * participant_count],
          participant_count, receiver_matches[receiver]);

      if (proposer_rank < current_proposer_rank) {
        ++blocking_count;
      }
    }
  }

  return blocking_count;
}

/*
 * Sums the proposers' ranks of their matched receivers.
 * Returns the total regret of the proposers.
 */
static uint32_t
gale_shapley_proposer_regret_sum(const uint32_t *proposer_rank,
                                 uint32_t participant_count,
                                 const uint32_t *proposer_matches) {
  uint32_t rank_sum = 0u;

  for (uint32_t proposer = 0u; proposer < participant_count; ++proposer) {
    rank_sum += proposer_rank[(size_t)proposer * participant_count +
                              proposer_matches[proposer]];
  }

  return rank_sum;
}

/*
 * Sums the receivers' ranks of their matched proposers.
 * Returns the total regret of the receivers.
 */
static uint32_t
gale_shapley_receiver_regret_sum(const uint32_t *receiver_rank,
                                 uint32_t participant_count,
                                 const uint32_t *receiver_matches) {
  uint32_t rank_sum = 0u;

  for (uint32_t receiver = 0u; receiver < participant_count; ++receiver) {
    rank_sum += receiver_rank[(size_t)receiver * participant_count +
                              receiver_matches[receiver]];
  }

  return rank_sum;
}

/*
 * Runs the hospital-residents algorithm with hospital capacities and a FIFO
 * queue of residents. Returns the number of residents assigned to a hospital.
 */
static uint32_t gale_shapley_hospital_residents_queue(
    const uint32_t *resident_preference, const uint32_t *hospital_rank,
    const uint32_t *capacity, uint32_t resident_count, uint32_t hospital_count,
    uint32_t *resident_matches) {
  uint32_t next_hospital_index[MAX_PARTICIPANTS] = {0};
  uint32_t enrolled_count[MAX_HOSPITALS] = {0};
  uint32_t enrolled_residents[MAX_HOSPITALS * MAX_ENROLLED_PER_HOSPITAL];
  uint32_t queue[QUEUE_CAPACITY];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t accepted_count = 0u;

  for (uint32_t resident = 0u; resident < resident_count; ++resident) {
    resident_matches[resident] = UINT32_MAX;
    queue[tail++] = resident;
  }

  while (head < tail) {
    uint32_t resident = queue[head++ & QUEUE_INDEX_MASK];

    if (next_hospital_index[resident] >= hospital_count) {
      continue;
    }

    uint32_t hospital = resident_preference[(size_t)resident * hospital_count +
                                            next_hospital_index[resident]++];

    if (enrolled_count[hospital] < capacity[hospital]) {
      enrolled_residents[(size_t)hospital * MAX_ENROLLED_PER_HOSPITAL +
                         enrolled_count[hospital]++] = resident;
      resident_matches[resident] = hospital;
      continue;
    }

    uint32_t worst_slot = 0u;

    for (uint32_t slot = 1u; slot < enrolled_count[hospital]; ++slot) {
      if (hospital_rank[(size_t)hospital * resident_count +
                        enrolled_residents[(size_t)hospital *
                                               MAX_ENROLLED_PER_HOSPITAL +
                                           slot]] >
          hospital_rank[(size_t)hospital * resident_count +
                        enrolled_residents[(size_t)hospital *
                                               MAX_ENROLLED_PER_HOSPITAL +
                                           worst_slot]]) {
        worst_slot = slot;
      }
    }

    uint32_t worst_resident =
        enrolled_residents[(size_t)hospital * MAX_ENROLLED_PER_HOSPITAL +
                           worst_slot];

    if (hospital_rank[(size_t)hospital * resident_count + resident] <
        hospital_rank[(size_t)hospital * resident_count + worst_resident]) {
      enrolled_residents[(size_t)hospital * MAX_ENROLLED_PER_HOSPITAL +
                         worst_slot] = resident;
      resident_matches[resident] = hospital;
      resident_matches[worst_resident] = UINT32_MAX;
      queue[tail++ & QUEUE_INDEX_MASK] = worst_resident;
    } else {
      queue[tail++ & QUEUE_INDEX_MASK] = resident;
    }
  }

  for (uint32_t resident = 0u; resident < resident_count; ++resident) {
    accepted_count += (uint32_t)(resident_matches[resident] != UINT32_MAX);
  }

  return accepted_count;
}

/*
 * Builds the sample instance, runs every matching variant and returns a
 * checksum-based exit code.
 */
int main(int argc, char **argv) {
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 5u;

  seed ^= (uint32_t)argc * 19u;

  enum { PARTICIPANT_COUNT = 8u, HOSPITAL_COUNT = 4u };

  uint32_t proposer_preference[PARTICIPANT_COUNT * PARTICIPANT_COUNT];
  uint32_t receiver_preference[PARTICIPANT_COUNT * PARTICIPANT_COUNT];
  uint32_t proposer_rank[PARTICIPANT_COUNT * PARTICIPANT_COUNT];
  uint32_t receiver_rank[PARTICIPANT_COUNT * PARTICIPANT_COUNT];
  uint32_t resident_preference[PARTICIPANT_COUNT * HOSPITAL_COUNT];
  uint32_t hospital_rank[HOSPITAL_COUNT * PARTICIPANT_COUNT];
  uint32_t capacity[HOSPITAL_COUNT] = {2u, 2u, 2u, 2u};

  for (uint32_t i = 0u; i < PARTICIPANT_COUNT; ++i) {
    for (uint32_t k = 0u; k < PARTICIPANT_COUNT; ++k) {
      proposer_preference[(size_t)i * PARTICIPANT_COUNT + k] =
          (i + k * 3u + seed) % PARTICIPANT_COUNT;
      receiver_preference[(size_t)i * PARTICIPANT_COUNT + k] =
          (i * 3u + k * 5u + seed + 1u) % PARTICIPANT_COUNT;
    }

    for (uint32_t k = 0u; k < HOSPITAL_COUNT; ++k) {
      resident_preference[(size_t)i * HOSPITAL_COUNT + k] =
          (i + k + seed) % HOSPITAL_COUNT;
    }
  }

  for (uint32_t hospital = 0u; hospital < HOSPITAL_COUNT; ++hospital) {
    for (uint32_t resident = 0u; resident < PARTICIPANT_COUNT; ++resident) {
      hospital_rank[(size_t)hospital * PARTICIPANT_COUNT +
                    ((resident + hospital * 3u + seed) % PARTICIPANT_COUNT)] =
          resident;
    }
  }

  gale_shapley_build_rank_matrix(proposer_preference, PARTICIPANT_COUNT,
                                 proposer_rank);
  gale_shapley_build_rank_matrix(receiver_preference, PARTICIPANT_COUNT,
                                 receiver_rank);

  uint32_t proposer_matches[PARTICIPANT_COUNT];
  uint32_t receiver_matches[PARTICIPANT_COUNT];
  uint32_t resident_matches[PARTICIPANT_COUNT];
  uint32_t accumulator = 0u;

  accumulator += gale_shapley_proposer_optimal_queue(
      proposer_preference, receiver_rank, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_check_stability_matrix(
      proposer_rank, receiver_rank, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_check_stability_linear(
      proposer_preference, receiver_preference, PARTICIPANT_COUNT,
      proposer_matches, receiver_matches);
  accumulator += gale_shapley_proposer_regret_sum(
      proposer_rank, PARTICIPANT_COUNT, proposer_matches);
  accumulator += gale_shapley_receiver_regret_sum(
      receiver_rank, PARTICIPANT_COUNT, receiver_matches);
  accumulator += gale_shapley_proposer_optimal_stack(
      proposer_preference, receiver_rank, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_proposer_optimal_scan(
      proposer_preference, receiver_rank, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_proposer_linear_preference(
      proposer_preference, receiver_preference, PARTICIPANT_COUNT,
      proposer_matches, receiver_matches);
  accumulator += gale_shapley_proposer_bitset_free(
      proposer_preference, receiver_rank, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_receiver_optimal_queue(
      proposer_rank, receiver_preference, PARTICIPANT_COUNT, proposer_matches,
      receiver_matches);
  accumulator += gale_shapley_hospital_residents_queue(
      resident_preference, hospital_rank, capacity, PARTICIPANT_COUNT,
      HOSPITAL_COUNT, resident_matches);

  uint32_t empty_argument_bit =
      (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;

  return (int)((accumulator ^ empty_argument_bit) & EXIT_CODE_MASK);
}
