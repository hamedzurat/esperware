// @esw loop switch signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define DATE_COUNT 32u

typedef struct {
  uint32_t year;
  uint32_t month;
  uint32_t day;
} Date;

/*
 * Returns the doomsday of the century from a lookup table.
 */
uint32_t doomsday_century_anchor_lookup_table(uint32_t year) {
  const uint32_t century_anchors[4] = {2u, 0u, 5u, 3u};

  return century_anchors[(year / 100u) & 0x3u];
}

/*
 * Returns the doomsday of the century from arithmetic.
 */
uint32_t doomsday_century_anchor_arithmetic(uint32_t year) {
  uint32_t century_index = year / 100u;

  return (5u * (century_index & 0x3u) + 2u) % 7u;
}

/*
 * Returns the weekday of the doomsday in the year, using divide-by-12 and
 * divide-by-4 steps.
 */
uint32_t doomsday_year_classic(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_lookup_table(year);
  uint32_t year_in_century = year % 100u;
  uint32_t dozen_count = year_in_century / 12u;
  uint32_t dozen_remainder = year_in_century % 12u;
  uint32_t dozen_remainder_quarter = dozen_remainder / 4u;

  return (anchor + dozen_count + dozen_remainder + dozen_remainder_quarter) %
         7u;
}

/*
 * Returns the weekday of the doomsday in the year, using the odd-plus-11
 * halving rule.
 */
uint32_t doomsday_year_odd_plus_11(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_arithmetic(year);
  uint32_t year_in_century = year % 100u;

  if ((year_in_century & 0x1u) != 0u) {
    year_in_century += 11u;
  }

  year_in_century >>= 1u;

  if ((year_in_century & 0x1u) != 0u) {
    year_in_century += 11u;
  }

  uint32_t weekday_remainder = year_in_century % 7u;

  return (anchor + (7u - weekday_remainder)) % 7u;
}

/*
 * Returns the same result as doomsday_year_odd_plus_11, using masks instead of
 * branches.
 */
uint32_t doomsday_year_odd_plus_11_masked(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_arithmetic(year);
  uint32_t year_in_century = year % 100u;

  year_in_century += 11u & (0u - (year_in_century & 0x1u));
  year_in_century >>= 1u;
  year_in_century += 11u & (0u - (year_in_century & 0x1u));

  uint32_t weekday_remainder = year_in_century % 7u;

  return (anchor + (7u - weekday_remainder)) % 7u;
}

/*
 * Returns the weekday of the doomsday in the year, using a direct quarter term.
 */
uint32_t doomsday_year_direct(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_lookup_table(year);
  uint32_t year_in_century = year % 100u;

  return (anchor + year_in_century + (year_in_century >> 2u)) % 7u;
}

/*
 * Returns the doomsday of the month from a lookup table, adding one in leap
 * January and February.
 */
uint32_t doomsday_month_lookup_table(uint32_t year, uint32_t month) {
  const uint32_t month_anchors[12] = {3u,  28u, 14u, 4u,  9u, 6u,
                                      11u, 8u,  5u,  10u, 7u, 12u};
  uint32_t is_leap_year =
      (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t anchor_day = month_anchors[(month - 1u) % 12u];

  if (is_leap_year != 0u && (month == 1u || month == 2u)) {
    anchor_day += 1u;
  }

  return anchor_day;
}

/*
 * Returns the doomsday of the month from a switch, adding one in leap January
 * and February. Returns 1 for any month outside 1 to 12.
 */
uint32_t doomsday_month_switch(uint32_t year, uint32_t month) {
  uint32_t is_leap_year =
      (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;

  switch (month) {
  case 1u:
    return 3u + is_leap_year;
  case 2u:
    return 28u + is_leap_year;
  case 3u:
    return 14u;
  case 4u:
    return 4u;
  case 5u:
    return 9u;
  case 6u:
    return 6u;
  case 7u:
    return 11u;
  case 8u:
    return 8u;
  case 9u:
    return 5u;
  case 10u:
    return 10u;
  case 11u:
    return 7u;
  case 12u:
    return 12u;
  default:
    return 1u;
  }
}

/*
 * Returns the weekday of a full date, with a signed modulo and correction.
 * Returns a value from 0 (Sunday) to 6 (Saturday).
 */
uint32_t doomsday_weekday_full(uint32_t year, uint32_t month, uint32_t day) {
  uint32_t year_doomsday = doomsday_year_odd_plus_11_masked(year);
  uint32_t month_anchor_day = doomsday_month_lookup_table(year, month);
  int32_t day_difference = (int32_t)day - (int32_t)month_anchor_day;
  int32_t weekday_signed = ((int32_t)year_doomsday + day_difference) % 7;

  if (weekday_signed < 0) {
    weekday_signed += 7;
  }

  return (uint32_t)weekday_signed;
}

/*
 * Returns the weekday of a full date, using a reciprocal multiply for the
 * modulo. Returns a value from 0 (Sunday) to 6 (Saturday).
 */
uint32_t doomsday_weekday_with_reciprocal_multiply(uint32_t year,
                                                   uint32_t month,
                                                   uint32_t day) {
  uint32_t year_doomsday = doomsday_year_direct(year);
  uint32_t month_anchor_day = doomsday_month_lookup_table(year, month);
  uint32_t shifted_sum = year_doomsday + day + 35u - month_anchor_day;
  // Reciprocal multiply approximation of floor(shifted / 7) for small inputs.
  uint32_t quotient_estimate = (shifted_sum * 9363u) >> 16u;
  uint32_t weekday_remainder = shifted_sum - quotient_estimate * 7u;

  return weekday_remainder >= 7u ? (weekday_remainder - 7u) : weekday_remainder;
}

/*
 * Folds the weekdays of a batch of dates into one accumulator.
 * Returns the accumulator value.
 */
uint32_t doomsday_batch_dates(const Date *dates, size_t count) {
  uint32_t accumulator = 0u;

  for (size_t i = 0u; i < count; ++i) {
    accumulator =
        accumulator * 11u +
        doomsday_weekday_full(dates[i].year, dates[i].month, dates[i].day);
  }

  return accumulator;
}

/*
 * Runs every doomsday variant on generated dates and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  Date dates[DATE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < DATE_COUNT; ++i) {
    dates[i].year = 1800u + ((seed * 9u + (uint32_t)i * 13u) % 400u);
    dates[i].month = ((seed + (uint32_t)i * 7u) % 12u) + 1u;
    dates[i].day = ((seed + (uint32_t)i * 5u) % 28u) + 1u;
  }

  uint32_t first_year = dates[0].year;
  uint32_t first_month = dates[0].month;
  uint32_t first_day = dates[0].day;
  uint32_t checksum =
      doomsday_century_anchor_lookup_table(first_year) ^
      (doomsday_century_anchor_arithmetic(first_year) << 1u) ^
      (doomsday_year_classic(first_year) << 2u) ^
      (doomsday_year_odd_plus_11(first_year) << 3u) ^
      (doomsday_year_odd_plus_11_masked(first_year) << 4u) ^
      doomsday_year_direct(first_year) ^
      doomsday_month_lookup_table(first_year, first_month) ^
      doomsday_month_switch(first_year, first_month) ^
      doomsday_weekday_full(first_year, first_month, first_day) ^
      doomsday_weekday_with_reciprocal_multiply(first_year, first_month,
                                                first_day) ^
      doomsday_batch_dates(dates, DATE_COUNT);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
