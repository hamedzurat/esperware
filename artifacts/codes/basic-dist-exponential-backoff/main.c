// @esw loop array static_local char
#include <stddef.h>
#include <stdint.h>

/*
 * Advances a 32-bit xorshift random state by one step.
 * Returns the next state, using a fixed non-zero value when the state is zero.
 */
uint32_t xorshift32_step(uint32_t state) {
  uint32_t next_value = state == 0u ? 0x6d2b79f5u : state;

  next_value ^= next_value << 13u;
  next_value ^= next_value >> 17u;
  next_value ^= next_value << 5u;

  return next_value;
}

/*
 * Computes base_delay doubled attempt times, clamped to delay_cap.
 * Returns the clamped delay.
 */
uint32_t backoff_shift_clamp(uint32_t base_delay, uint32_t attempt,
                             uint32_t delay_cap) {
  uint32_t shift_amount = attempt > 31u ? 31u : attempt;
  uint64_t delay = (uint64_t)base_delay << shift_amount;

  return delay > (uint64_t)delay_cap ? delay_cap : (uint32_t)delay;
}

/*
 * Computes base_delay multiplied by factor once per attempt, stopping at
 * delay_cap. Returns the delay, clamped to delay_cap.
 */
uint32_t backoff_mul_saturate(uint32_t base_delay, uint32_t factor,
                              uint32_t attempt, uint32_t delay_cap) {
  uint64_t delay = (uint64_t)base_delay;

  if (delay >= (uint64_t)delay_cap) {
    return delay_cap;
  }

  for (uint32_t i = 0; i < attempt; ++i) {
    delay *= (uint64_t)factor;

    if (delay >= (uint64_t)delay_cap) {
      return delay_cap;
    }
  }

  return (uint32_t)delay;
}

/*
 * Scales a power-of-two multiplier from a table by the scale, capping the
 * attempt index at 11. Returns the scaled delay.
 */
uint32_t backoff_lookup_table(uint32_t attempt, uint32_t scale) {
  static const uint16_t multiplier_table[12] = {
      1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 1024u};
  size_t table_index = attempt < 11u ? (size_t)attempt : 11u;

  return (uint32_t)multiplier_table[table_index] * scale;
}

/*
 * Picks a full-jitter delay uniformly from 0 to the clamped backoff limit.
 * Returns the chosen delay.
 */
uint32_t jitter_full(uint32_t base_delay, uint32_t attempt, uint32_t delay_cap,
                     uint32_t *random_state) {
  uint32_t delay_limit = backoff_shift_clamp(base_delay, attempt, delay_cap);

  *random_state = xorshift32_step(*random_state);

  if (delay_limit == 0u) {
    return 0u;
  }

  return *random_state % (delay_limit + 1u);
}

/*
 * Picks an equal-jitter delay from half the clamped backoff limit up to the
 * full limit. Returns the chosen delay.
 */
uint32_t jitter_equal(uint32_t base_delay, uint32_t attempt, uint32_t delay_cap,
                      uint32_t *random_state) {
  uint32_t delay_limit = backoff_shift_clamp(base_delay, attempt, delay_cap);
  uint32_t half_limit = delay_limit >> 1u;

  *random_state = xorshift32_step(*random_state);

  return half_limit + (*random_state % (half_limit + 1u));
}

/*
 * Picks a decorrelated-jitter delay from base_delay up to three times the
 * previous delay. Returns the chosen delay.
 */
uint32_t jitter_decorrelated(uint32_t base_delay, uint32_t previous_delay,
                             uint32_t delay_cap, uint32_t *random_state) {
  uint64_t upper_bound = (uint64_t)previous_delay * 3u;

  if (upper_bound < (uint64_t)base_delay) {
    upper_bound = (uint64_t)base_delay;
  }

  if (upper_bound > (uint64_t)delay_cap) {
    upper_bound = (uint64_t)delay_cap;
  }

  uint32_t jitter_span = (uint32_t)(upper_bound - (uint64_t)base_delay) + 1u;

  *random_state = xorshift32_step(*random_state);

  return base_delay + (*random_state % jitter_span);
}

/*
 * Picks a CSMA/CD backoff delay as a random number of slots within a mask.
 * Returns the delay in time units.
 */
uint32_t backoff_csmacd_slot(uint32_t attempt, uint32_t slot_time,
                             uint32_t *random_state) {
  uint32_t collision_exponent = attempt > 10u ? 10u : attempt;
  uint32_t slot_mask = (1u << collision_exponent) - 1u;

  *random_state = xorshift32_step(*random_state);

  return (*random_state & slot_mask) * slot_time;
}

/*
 * Sums the truncated backoff delays for the given number of retries.
 * Returns the total delay.
 */
uint64_t backoff_truncated_retry_sum(uint32_t base_delay, uint32_t retries,
                                     uint32_t delay_cap) {
  uint64_t total_delay = 0;

  for (uint32_t i = 0; i < retries; ++i) {
    total_delay += (uint64_t)backoff_shift_clamp(base_delay, i, delay_cap);
  }

  return total_delay;
}

/*
 * Sums the backoff delays for the given retries using a geometric series up to
 * delay_cap. Returns the total delay.
 */
uint64_t backoff_geometric_sum(uint32_t base_delay, uint32_t retries,
                               uint32_t delay_cap) {
  uint32_t uncapped_retry_count = 0;
  uint64_t current_delay = (uint64_t)base_delay;

  while (uncapped_retry_count < retries &&
         current_delay < (uint64_t)delay_cap) {
    current_delay <<= 1u;
    ++uncapped_retry_count;
  }

  uint64_t uncapped_delay_sum =
      uncapped_retry_count == 0u
          ? 0u
          : (uint64_t)base_delay * ((UINT64_C(1) << uncapped_retry_count) - 1u);
  uint64_t capped_delay_sum =
      (uint64_t)(retries - uncapped_retry_count) * (uint64_t)delay_cap;

  return uncapped_delay_sum + capped_delay_sum;
}

/*
 * Counts how many backoff attempts fit into the time budget before it runs out.
 * Returns the number of attempts.
 */
uint32_t backoff_deadline_fit(uint32_t base_delay, uint32_t delay_cap,
                              uint64_t budget) {
  uint64_t used_budget = 0;
  uint32_t attempt = 0;

  while (attempt < 64u) {
    uint64_t attempt_delay =
        (uint64_t)backoff_shift_clamp(base_delay, attempt, delay_cap);

    if (attempt_delay > budget - used_budget) {
      break;
    }

    used_budget += attempt_delay;
    ++attempt;
  }

  return attempt;
}

/*
 * Doubles the delay on each failure event and shrinks it by step on each
 * success. Returns the final delay.
 */
uint32_t backoff_additive_reset(const uint8_t *events, size_t count,
                                uint32_t base_delay, uint32_t step,
                                uint32_t delay_cap) {
  uint32_t delay = base_delay;

  for (size_t i = 0; i < count; ++i) {
    if (events[i] != 0u) {
      uint64_t doubled_delay = (uint64_t)delay << 1u;

      delay = doubled_delay > (uint64_t)delay_cap ? delay_cap
                                                  : (uint32_t)doubled_delay;
    } else if (delay > base_delay + step) {
      delay -= step;
    } else {
      delay = base_delay;
    }
  }

  return delay;
}

/*
 * Returns the off time in milliseconds that keeps a transmitter within
 * duty_cycle_percent after airtime_ms of transmission. Returns UINT32_MAX for
 * an invalid duty cycle.
 */
uint32_t backoff_duty_cycle_off_time_ms(uint32_t airtime_ms,
                                        uint32_t duty_cycle_percent) {
  if (duty_cycle_percent == 0u || duty_cycle_percent > 100u) {
    return UINT32_MAX;
  }

  uint64_t off_time_ms =
      (uint64_t)airtime_ms * (100u - duty_cycle_percent) / duty_cycle_percent;

  return off_time_ms > UINT32_MAX ? UINT32_MAX : (uint32_t)off_time_ms;
}

/*
 * Runs every backoff variant on generated inputs and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  uint8_t events[24];
  uint32_t random_state = 0x13579bdfu ^ (uint32_t)argc ^
                          ((uint32_t)(unsigned char)argv[0][0] << 8u);
  uint32_t base_delay = 10u + ((uint32_t)argc & 0x7u);
  uint32_t delay_cap = 1000u;

  for (size_t i = 0; i < 24u; ++i) {
    random_state = xorshift32_step(random_state);
    events[i] = (uint8_t)(random_state & 1u);
  }

  uint32_t attempt = 4u + ((uint32_t)argc & 0x7u);
  uint32_t mul_saturate_delay =
      backoff_mul_saturate(base_delay, 3u, attempt, delay_cap);
  uint32_t lookup_table_delay = backoff_lookup_table(attempt, 5u);
  uint32_t jitter_full_delay =
      jitter_full(base_delay, attempt, delay_cap, &random_state);
  uint32_t jitter_equal_delay =
      jitter_equal(base_delay, attempt, delay_cap, &random_state);
  uint32_t jitter_decorrelated_delay = jitter_decorrelated(
      base_delay, jitter_full_delay, delay_cap, &random_state);
  uint32_t csmacd_slot_delay = backoff_csmacd_slot(attempt, 16u, &random_state);
  uint64_t truncated_retry_sum =
      backoff_truncated_retry_sum(base_delay, 12u, delay_cap);
  uint64_t geometric_sum = backoff_geometric_sum(base_delay, 12u, delay_cap);
  uint32_t deadline_fit_attempts =
      backoff_deadline_fit(base_delay, delay_cap, 2500u);
  uint32_t additive_reset_delay =
      backoff_additive_reset(events, 24u, base_delay, 15u, delay_cap);

  uint64_t accumulator = (uint64_t)mul_saturate_delay + lookup_table_delay +
                         jitter_full_delay + jitter_equal_delay +
                         jitter_decorrelated_delay + csmacd_slot_delay +
                         truncated_retry_sum + geometric_sum +
                         deadline_fit_attempts + additive_reset_delay;

  uint32_t duty_cycle_off_time_ms =
      backoff_duty_cycle_off_time_ms(base_delay + attempt * 8u, 1u);

  return (int)((accumulator ^ duty_cycle_off_time_ms) & 0x7fu) +
         (argv[0][0] == 0);
}
