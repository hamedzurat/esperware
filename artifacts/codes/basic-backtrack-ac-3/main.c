// @esw loop switch signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define DOMAIN_VALUE_COUNT 12u
#define QUEUE_CAPACITY 128u
#define UINT32_BIT_COUNT 32u
#define MAX_ARC_COUNT 20
#define VARIABLE_COUNT 8
#define EXTRA_ARC_COUNT 6u

struct ConstraintArc {
  uint8_t source;
  uint8_t destination;
  uint8_t relation;
};

/*
 * Keeps only the source values that have a supporting destination value under
 * the relation. Returns 1 if the source domain changed, otherwise 0.
 */
uint32_t revise_arc_inequality(uint16_t *domains, uint8_t source_variable,
                               uint8_t destination_variable, uint8_t relation) {
  uint16_t source_domain = domains[source_variable];
  uint16_t destination_domain = domains[destination_variable];
  uint16_t kept_domain = 0u;

  for (uint32_t source_value = 0; source_value < DOMAIN_VALUE_COUNT;
       ++source_value) {
    if ((source_domain & (1u << source_value)) == 0u) {
      continue;
    }

    uint32_t has_support = 0u;

    for (uint32_t destination_value = 0; destination_value < DOMAIN_VALUE_COUNT;
         ++destination_value) {
      if ((destination_domain & (1u << destination_value)) == 0u) {
        continue;
      }

      uint32_t is_pair_supported = 0u;

      switch (relation) {
      case 0u:
        is_pair_supported = source_value != destination_value;
        break;
      case 1u:
        is_pair_supported = source_value < destination_value;
        break;
      case 2u:
        is_pair_supported = source_value > destination_value;
        break;
      case 3u:
        is_pair_supported = source_value == destination_value;
        break;
      default:
        break;
      }

      if (is_pair_supported != 0u) {
        has_support = 1u;
        break;
      }
    }

    if (has_support != 0u) {
      kept_domain |= (uint16_t)(1u << source_value);
    }
  }

  uint32_t domain_changed = kept_domain != source_domain ? 1u : 0u;

  domains[source_variable] = kept_domain;
  return domain_changed;
}

/*
 * Limits the source domain to values below the largest value of the destination
 * domain. Returns 1 if the source domain changed, otherwise 0.
 */
uint32_t revise_arc_bitmask_less_than(uint16_t *domains,
                                      uint8_t source_variable,
                                      uint8_t destination_variable) {
  uint16_t destination_domain = domains[destination_variable];

  if (destination_domain == 0u) {
    uint32_t domain_changed = domains[source_variable] != 0u ? 1u : 0u;

    domains[source_variable] = 0u;
    return domain_changed;
  }

  uint32_t max_value = DOMAIN_VALUE_COUNT - 1u;

  while (max_value > 0u && (destination_domain & (1u << max_value)) == 0u) {
    --max_value;
  }

  uint16_t mask = max_value == 0u ? 0u : (uint16_t)((1u << max_value) - 1u);
  uint16_t next_domain = (uint16_t)(domains[source_variable] & mask);
  uint32_t domain_changed = next_domain != domains[source_variable] ? 1u : 0u;

  domains[source_variable] = next_domain;
  return domain_changed;
}

/*
 * Limits the source domain to values above the smallest value of the
 * destination domain. Returns 1 if the source domain changed, otherwise 0.
 */
uint32_t revise_arc_bitmask_greater_than(uint16_t *domains,
                                         uint8_t source_variable,
                                         uint8_t destination_variable) {
  uint16_t destination_domain = domains[destination_variable];

  if (destination_domain == 0u) {
    uint32_t domain_changed = domains[source_variable] != 0u ? 1u : 0u;

    domains[source_variable] = 0u;
    return domain_changed;
  }

  uint32_t min_value = 0u;

  while (min_value < DOMAIN_VALUE_COUNT &&
         (destination_domain & (1u << min_value)) == 0u) {
    ++min_value;
  }

  uint16_t mask = min_value >= DOMAIN_VALUE_COUNT - 1u
                      ? 0u
                      : (uint16_t)(~((1u << (min_value + 1u)) - 1u));
  uint16_t next_domain = (uint16_t)(domains[source_variable] & mask);
  uint32_t domain_changed = next_domain != domains[source_variable] ? 1u : 0u;

  domains[source_variable] = next_domain;
  return domain_changed;
}

/*
 * Keeps only the source values whose support mask overlaps the destination
 * domain. Returns 1 if the source domain changed, otherwise 0.
 */
uint32_t revise_arc_table(uint16_t *domains, uint8_t source_variable,
                          uint8_t destination_variable,
                          const uint16_t *support_masks) {
  uint16_t source_domain = domains[source_variable];
  uint16_t destination_domain = domains[destination_variable];
  uint16_t kept_domain = 0u;

  for (uint32_t source_value = 0; source_value < DOMAIN_VALUE_COUNT;
       ++source_value) {
    if ((source_domain & (1u << source_value)) != 0u &&
        (support_masks[source_value] & destination_domain) != 0u) {
      kept_domain |= (uint16_t)(1u << source_value);
    }
  }

  uint32_t domain_changed = kept_domain != source_domain ? 1u : 0u;

  domains[source_variable] = kept_domain;
  return domain_changed;
}

/*
 * Removes the destination value from the source domain when the destination
 * domain holds exactly one value. Returns 1 if the source domain changed,
 * otherwise 0.
 */
uint32_t revise_arc_all_different_pair(uint16_t *domains,
                                       uint8_t source_variable,
                                       uint8_t destination_variable) {
  uint16_t destination_domain = domains[destination_variable];
  uint16_t lowest_cleared_domain =
      (uint16_t)(destination_domain & (uint16_t)(destination_domain - 1u));
  uint32_t is_single_value =
      (destination_domain != 0u && lowest_cleared_domain == 0u) ? 1u : 0u;
  uint16_t cleared_bits = is_single_value != 0u ? destination_domain : 0u;
  uint16_t next_domain =
      (uint16_t)(domains[source_variable] & (uint16_t)(~cleared_bits));
  uint32_t domain_changed = next_domain != domains[source_variable] ? 1u : 0u;

  domains[source_variable] = next_domain;
  return domain_changed;
}

/*
 * Runs AC-3 with a first-in first-out queue of arcs until no domain changes.
 * Returns the number of arc revisions made.
 */
uint32_t ac3_first_in_first_out_queue(uint16_t *domains,
                                      const struct ConstraintArc *arcs,
                                      size_t arc_count) {
  size_t arc_queue[QUEUE_CAPACITY];
  size_t queue_head = 0;
  size_t queue_tail = 0;

  for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
    arc_queue[queue_tail] = arc_index;
    ++queue_tail;
  }

  uint32_t revision_count = 0u;

  while (queue_head != queue_tail) {
    size_t queued_arc_index = arc_queue[queue_head];

    queue_head = (queue_head + 1u) & (QUEUE_CAPACITY - 1u);

    struct ConstraintArc arc = arcs[queued_arc_index];

    ++revision_count;

    if (revise_arc_inequality(domains, arc.source, arc.destination,
                              arc.relation) != 0u) {
      if (domains[arc.source] == 0u) {
        return revision_count;
      }

      for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
        if (arcs[arc_index].destination == arc.source &&
            arcs[arc_index].source != arc.destination) {
          size_t next_tail = (queue_tail + 1u) & (QUEUE_CAPACITY - 1u);

          if (next_tail != queue_head) {
            arc_queue[queue_tail] = arc_index;
            queue_tail = next_tail;
          }
        }
      }
    }
  }

  return revision_count;
}

/*
 * Runs AC-3 with a last-in first-out stack of arcs until no domain changes.
 * Returns the number of arc revisions made.
 */
uint32_t ac3_last_in_first_out_stack(uint16_t *domains,
                                     const struct ConstraintArc *arcs,
                                     size_t arc_count) {
  size_t arc_stack[QUEUE_CAPACITY];
  size_t stack_top = 0;

  for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
    arc_stack[stack_top] = arc_index;
    ++stack_top;
  }

  uint32_t revision_count = 0u;

  while (stack_top > 0u) {
    --stack_top;

    struct ConstraintArc arc = arcs[arc_stack[stack_top]];

    ++revision_count;

    if (revise_arc_inequality(domains, arc.source, arc.destination,
                              arc.relation) != 0u) {
      if (domains[arc.source] == 0u) {
        return revision_count;
      }

      for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
        if (arcs[arc_index].destination == arc.source &&
            arcs[arc_index].source != arc.destination &&
            stack_top < QUEUE_CAPACITY) {
          arc_stack[stack_top] = arc_index;
          ++stack_top;
        }
      }
    }
  }

  return revision_count;
}

/*
 * Runs AC-3, always revising the pending arc whose destination domain has the
 * fewest values. Returns the number of arc revisions made.
 */
uint32_t ac3_min_domain_priority(uint16_t *domains,
                                 const struct ConstraintArc *arcs,
                                 size_t arc_count) {
  uint32_t pending_arcs =
      arc_count < UINT32_BIT_COUNT ? ((1u << arc_count) - 1u) : 0xffffffffu;
  uint32_t revision_count = 0u;

  while (pending_arcs != 0u) {
    size_t best_arc_index = 0;
    uint32_t best_value_count = UINT32_BIT_COUNT;

    for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
      if ((pending_arcs & (1u << arc_index)) == 0u) {
        continue;
      }

      uint16_t remaining_domain = domains[arcs[arc_index].destination];
      uint32_t value_count = 0u;

      while (remaining_domain != 0u) {
        remaining_domain &= (uint16_t)(remaining_domain - 1u);
        ++value_count;
      }

      if (value_count < best_value_count) {
        best_value_count = value_count;
        best_arc_index = arc_index;
      }
    }

    pending_arcs &= ~(1u << best_arc_index);

    struct ConstraintArc arc = arcs[best_arc_index];

    ++revision_count;

    if (revise_arc_inequality(domains, arc.source, arc.destination,
                              arc.relation) != 0u) {
      if (domains[arc.source] == 0u) {
        return revision_count;
      }

      for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
        if (arcs[arc_index].destination == arc.source &&
            arcs[arc_index].source != arc.destination) {
          pending_arcs |= 1u << arc_index;
        }
      }
    }
  }

  return revision_count;
}

/*
 * Revises every arc in repeated sweeps until a full sweep changes no domain.
 * Returns the number of arc revisions made.
 */
uint32_t ac3_fixpoint_sweep(uint16_t *domains, const struct ConstraintArc *arcs,
                            size_t arc_count) {
  uint32_t revision_count = 0u;
  uint32_t any_domain_changed = 1u;

  while (any_domain_changed != 0u) {
    any_domain_changed = 0u;

    for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
      struct ConstraintArc arc = arcs[arc_index];

      ++revision_count;

      if (revise_arc_inequality(domains, arc.source, arc.destination,
                                arc.relation) != 0u) {
        if (domains[arc.source] == 0u) {
          return revision_count;
        }

        any_domain_changed = 1u;
      }
    }
  }

  return revision_count;
}

/*
 * Runs AC-3 with a bitset of pending arcs, revising the lowest pending arc
 * first. Returns the number of arc revisions made.
 */
uint32_t ac3_bitset_worklist(uint16_t *domains,
                             const struct ConstraintArc *arcs,
                             size_t arc_count) {
  uint32_t pending_work =
      arc_count < UINT32_BIT_COUNT ? ((1u << arc_count) - 1u) : 0xffffffffu;
  uint32_t revision_count = 0u;

  while (pending_work != 0u) {
    uint32_t lowest_bit = pending_work & (uint32_t)(0u - pending_work);

    pending_work ^= lowest_bit;

    size_t queued_arc_index = 0;

    while (queued_arc_index < arc_count &&
           (1u << queued_arc_index) != lowest_bit) {
      ++queued_arc_index;
    }

    struct ConstraintArc arc = arcs[queued_arc_index];

    ++revision_count;

    if (revise_arc_inequality(domains, arc.source, arc.destination,
                              arc.relation) != 0u) {
      if (domains[arc.source] == 0u) {
        return revision_count;
      }

      for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
        if (arcs[arc_index].destination == arc.source &&
            arcs[arc_index].source != arc.destination) {
          pending_work |= 1u << arc_index;
        }
      }
    }
  }

  return revision_count;
}

/*
 * Assigns a value to one variable and propagates the change to the arcs that
 * point at it. Returns 1 if no domain became empty, otherwise 0.
 */
uint32_t ac3_forward_check_step(uint16_t *domains,
                                const struct ConstraintArc *arcs,
                                size_t arc_count, uint8_t variable,
                                uint16_t value_bit) {
  domains[variable] = (uint16_t)(domains[variable] & value_bit);

  if (domains[variable] == 0u) {
    return 0u;
  }

  for (size_t arc_index = 0; arc_index < arc_count; ++arc_index) {
    if (arcs[arc_index].destination == variable) {
      struct ConstraintArc arc = arcs[arc_index];

      revise_arc_inequality(domains, arc.source, arc.destination, arc.relation);

      if (domains[arc.source] == 0u) {
        return 0u;
      }
    }
  }

  return 1u;
}

/*
 * Counts the remaining values across all variable domains.
 * Returns the total number of set bits.
 */
uint32_t count_domain_bits_total(const uint16_t *domains,
                                 size_t variable_count) {
  uint32_t total_count = 0u;

  for (size_t variable_index = 0; variable_index < variable_count;
       ++variable_index) {
    uint16_t remaining_domain = domains[variable_index];

    while (remaining_domain != 0u) {
      remaining_domain &= (uint16_t)(remaining_domain - 1u);
      ++total_count;
    }
  }

  return total_count;
}

/*
 * Runs every AC-3 variant on the same generated constraints and domains.
 * Returns an exit code derived from the revision counts and the remaining
 * domain values.
 */
int main(int argc, char **argv) {
  const size_t variable_count = VARIABLE_COUNT;
  uint32_t seed = (uint32_t)argc * 11u + (uint32_t)(unsigned char)argv[0][0];
  struct ConstraintArc arcs[MAX_ARC_COUNT];
  size_t arc_count = 0;

  for (uint8_t i = 0; i + 1u < (uint8_t)variable_count; ++i) {
    uint8_t relation = (uint8_t)((i + seed) % 3u);

    arcs[arc_count].source = i;
    arcs[arc_count].destination = (uint8_t)(i + 1u);
    arcs[arc_count].relation = relation;
    ++arc_count;

    arcs[arc_count].source = (uint8_t)(i + 1u);
    arcs[arc_count].destination = i;
    arcs[arc_count].relation = relation == 1u ? 2u : (relation == 2u ? 1u : 0u);
    ++arc_count;
  }

  for (uint8_t i = 0; i < EXTRA_ARC_COUNT; ++i) {
    arcs[arc_count].source = i;
    arcs[arc_count].destination = (uint8_t)((i + 2u) % variable_count);
    arcs[arc_count].relation = 0u;
    ++arc_count;
  }

  uint16_t base_domains[VARIABLE_COUNT];
  uint16_t fifo_domains[VARIABLE_COUNT];
  uint16_t lifo_domains[VARIABLE_COUNT];
  uint16_t priority_domains[VARIABLE_COUNT];
  uint16_t sweep_domains[VARIABLE_COUNT];
  uint16_t bitset_domains[VARIABLE_COUNT];
  uint16_t propagation_domains[VARIABLE_COUNT];
  uint16_t support_masks[DOMAIN_VALUE_COUNT];

  for (size_t value_index = 0; value_index < DOMAIN_VALUE_COUNT;
       ++value_index) {
    support_masks[value_index] = (uint16_t)(0x0fffu & ~(1u << value_index));
  }

  for (size_t variable_index = 0; variable_index < variable_count;
       ++variable_index) {
    base_domains[variable_index] =
        (uint16_t)(0x01ffu |
                   (1u << ((variable_index + seed) % DOMAIN_VALUE_COUNT)));
    fifo_domains[variable_index] = base_domains[variable_index];
    lifo_domains[variable_index] = base_domains[variable_index];
    priority_domains[variable_index] = base_domains[variable_index];
    sweep_domains[variable_index] = base_domains[variable_index];
    bitset_domains[variable_index] = base_domains[variable_index];
    propagation_domains[variable_index] = base_domains[variable_index];
  }

  uint32_t fifo_revisions =
      ac3_first_in_first_out_queue(fifo_domains, arcs, arc_count);
  uint32_t lifo_revisions =
      ac3_last_in_first_out_stack(lifo_domains, arcs, arc_count);
  uint32_t priority_revisions =
      ac3_min_domain_priority(priority_domains, arcs, arc_count);
  uint32_t sweep_revisions = ac3_fixpoint_sweep(sweep_domains, arcs, arc_count);
  uint32_t bitset_revisions =
      ac3_bitset_worklist(bitset_domains, arcs, arc_count);
  uint32_t forward_check_result = ac3_forward_check_step(
      propagation_domains, arcs, arc_count, 0u, (uint16_t)(1u << (seed % 6u)));
  uint32_t less_than_changed =
      revise_arc_bitmask_less_than(propagation_domains, 1u, 2u);
  uint32_t greater_than_changed =
      revise_arc_bitmask_greater_than(propagation_domains, 3u, 4u);
  uint32_t table_changed =
      revise_arc_table(propagation_domains, 5u, 6u, support_masks);
  uint32_t all_different_changed =
      revise_arc_all_different_pair(propagation_domains, 6u, 0u);
  uint32_t fifo_remaining_values =
      count_domain_bits_total(fifo_domains, variable_count);
  uint32_t lifo_remaining_values =
      count_domain_bits_total(lifo_domains, variable_count);
  uint32_t priority_remaining_values =
      count_domain_bits_total(priority_domains, variable_count);
  uint32_t sweep_remaining_values =
      count_domain_bits_total(sweep_domains, variable_count);
  uint32_t bitset_remaining_values =
      count_domain_bits_total(bitset_domains, variable_count);
  uint32_t propagation_remaining_values =
      count_domain_bits_total(propagation_domains, variable_count);

  uint32_t revision_total =
      fifo_revisions + lifo_revisions + priority_revisions + sweep_revisions +
      bitset_revisions + forward_check_result + less_than_changed +
      greater_than_changed + table_changed + all_different_changed;
  uint32_t remaining_values_total =
      fifo_remaining_values + lifo_remaining_values +
      priority_remaining_values + sweep_remaining_values +
      bitset_remaining_values + propagation_remaining_values;
  uint32_t accumulator = revision_total;

  accumulator ^= remaining_values_total;
  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
