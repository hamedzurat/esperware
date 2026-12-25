// @esw loop switch array char struct
#include <stddef.h>
#include <stdint.h>

#define DATE_COUNT 32u

typedef struct {
  uint32_t year;
  uint32_t month;
  uint32_t day;
} Date;

/*
 * Computes the Zeller weekday for a Gregorian date with a branch that shifts
 * January and February. Returns the weekday, from 0 (Saturday) to 6 (Friday).
 */
uint32_t zeller_gregorian_branch(uint32_t year, uint32_t month, uint32_t day) {
  if (month < 3u) {
    month += 12u;
    year -= 1u;
  }

  uint32_t year_in_century = year % 100u;
  uint32_t century = year / 100u;
  uint32_t weekday = (day + (13u * (month + 1u)) / 5u + year_in_century +
                      year_in_century / 4u + century / 4u + 5u * century) %
                     7u;

  return weekday;
}

/*
 * Computes the Zeller weekday for a Gregorian date without branches.
 * Returns the weekday, from 0 (Saturday) to 6 (Friday).
 */
uint32_t zeller_gregorian_branchless(uint32_t year, uint32_t month,
                                     uint32_t day) {
  uint32_t is_january_or_february = (14u - month) / 12u;
  uint32_t adjusted_year = year - is_january_or_february;
  uint32_t adjusted_month = month + 12u * is_january_or_february;
  uint32_t year_in_century = adjusted_year % 100u;
  uint32_t century = adjusted_year / 100u;

  return (day + (13u * (adjusted_month + 1u)) / 5u + year_in_century +
          year_in_century / 4u + century / 4u + 5u * century) %
         7u;
}

/*
 * Computes the Gregorian weekday with Monday as 0 and Sunday as 6.
 * Returns the ISO weekday index.
 */
uint32_t zeller_gregorian_iso_monday_based(uint32_t year, uint32_t month,
                                           uint32_t day) {
  uint32_t weekday = zeller_gregorian_branchless(year, month, day);

  return (weekday + 5u) % 7u;
}

/*
 * Computes the Zeller weekday for a Julian date with a branch that shifts
 * January and February. Returns the weekday, from 0 (Saturday) to 6 (Friday).
 */
uint32_t zeller_julian_branch(uint32_t year, uint32_t month, uint32_t day) {
  if (month < 3u) {
    month += 12u;
    year -= 1u;
  }

  uint32_t year_in_century = year % 100u;
  uint32_t century = year / 100u;

  return (day + (13u * (month + 1u)) / 5u + year_in_century +
          year_in_century / 4u + 5u + 6u * century) %
         7u;
}

/*
 * Computes the weekday with Sakamoto's method and a month offset table.
 * Returns the weekday, from 0 (Sunday) to 6 (Saturday).
 */
uint32_t zeller_sakamoto_lookup_table(uint32_t year, uint32_t month,
                                      uint32_t day) {
  const uint32_t month_offsets[12] = {0u, 3u, 2u, 5u, 0u, 3u,
                                      5u, 1u, 4u, 6u, 2u, 4u};

  if (month < 3u) {
    year -= 1u;
  }

  return (year + year / 4u - year / 100u + year / 400u +
          month_offsets[(month - 1u) % 12u] + day) %
         7u;
}

/*
 * Computes the weekday with Gauss's method and a month offset table.
 * Returns the weekday, from 0 (Sunday) to 6 (Saturday).
 */
uint32_t zeller_gauss_lookup_table(uint32_t year, uint32_t month,
                                   uint32_t day) {
  const uint32_t month_offsets[12] = {0u, 3u, 3u, 6u, 1u, 4u,
                                      6u, 2u, 5u, 0u, 3u, 5u};
  uint32_t previous_year = year - 1u;
  uint32_t january_first_weekday =
      (1u + 5u * (previous_year % 4u) + 4u * (previous_year % 100u) +
       6u * (previous_year % 400u)) %
      7u;
  uint32_t is_leap_year =
      (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t leap_adjustment = (month > 2u) ? is_leap_year : 0u;

  return (january_first_weekday + month_offsets[(month - 1u) % 12u] + day - 1u +
          leap_adjustment) %
         7u;
}

/*
 * Computes the weekday with Schwerdtfeger's method.
 * Returns the weekday, from 0 (Sunday) to 6 (Saturday).
 */
uint32_t zeller_schwerdtfeger(uint32_t year, uint32_t month, uint32_t day) {
  const uint32_t century_offsets[4] = {0u, 5u, 3u, 1u};
  const uint32_t month_offsets[12] = {0u, 3u, 2u, 5u, 0u, 3u,
                                      5u, 1u, 4u, 6u, 2u, 4u};
  uint32_t adjusted_year = month >= 3u ? year : (year - 1u);
  uint32_t year_in_century = adjusted_year % 100u;
  uint32_t century = adjusted_year / 100u;
  uint32_t month_offset = month_offsets[(month - 1u) % 12u];
  uint32_t century_offset = century_offsets[century & 0x3u];

  return (day + month_offset + century_offset + year_in_century +
          year_in_century / 4u) %
         7u;
}

/*
 * Computes the weekday with the key value method.
 * Returns the weekday, from 0 (Sunday) to 6 (Saturday).
 */
uint32_t zeller_key_value_method(uint32_t year, uint32_t month, uint32_t day) {
  const uint32_t month_keys[12] = {1u, 4u, 4u, 0u, 2u, 5u,
                                   0u, 3u, 6u, 1u, 4u, 6u};
  const uint32_t century_keys[4] = {6u, 4u, 2u, 0u};
  uint32_t year_in_century = year % 100u;
  uint32_t century = year / 100u;
  uint32_t is_leap_year =
      (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t weekday_sum = year_in_century + year_in_century / 4u + day +
                         month_keys[(month - 1u) % 12u] +
                         century_keys[century & 0x3u];

  if (is_leap_year != 0u && month <= 2u) {
    weekday_sum += 6u;
  }

  return weekday_sum % 7u;
}

/*
 * Computes the weekday with Sakamoto's method, looking up the month offset in a
 * switch. Returns the weekday, from 0 (Sunday) to 6 (Saturday), or 0 for an
 * invalid month.
 */
uint32_t zeller_month_switch(uint32_t year, uint32_t month, uint32_t day) {
  uint32_t month_offset = 0u;

  switch (month) {
  case 1u:
    month_offset = 0u;
    break;
  case 2u:
    month_offset = 3u;
    break;
  case 3u:
    month_offset = 2u;
    break;
  case 4u:
    month_offset = 5u;
    break;
  case 5u:
    month_offset = 0u;
    break;
  case 6u:
    month_offset = 3u;
    break;
  case 7u:
    month_offset = 5u;
    break;
  case 8u:
    month_offset = 1u;
    break;
  case 9u:
    month_offset = 4u;
    break;
  case 10u:
    month_offset = 6u;
    break;
  case 11u:
    month_offset = 2u;
    break;
  case 12u:
    month_offset = 4u;
    break;
  default:
    return 0u;
  }

  if (month < 3u) {
    year -= 1u;
  }

  return (year + year / 4u - year / 100u + year / 400u + month_offset + day) %
         7u;
}

/*
 * Counts the months of a year whose 13th day is a Friday.
 * Returns the count, from 0 to 12.
 */
uint32_t zeller_friday13_count(uint32_t year) {
  uint32_t friday_thirteen_count = 0u;

  for (uint32_t month = 1u; month <= 12u; ++month) {
    // Sakamoto: 0=Sunday .. 5=Friday.
    if (zeller_sakamoto_lookup_table(year, month, 13u) == 5u) {
      ++friday_thirteen_count;
    }
  }

  return friday_thirteen_count;
}

/*
 * Folds the weekdays of a batch of dates into one accumulator.
 * Returns the accumulator value.
 */
uint32_t zeller_batch_dates(const Date *dates, size_t count) {
  uint32_t accumulator = 0u;

  for (size_t i = 0u; i < count; ++i) {
    accumulator = accumulator * 9u + zeller_gregorian_branchless(dates[i].year,
                                                                 dates[i].month,
                                                                 dates[i].day);
  }

  return accumulator;
}

/*
 * Runs every Zeller variant on generated dates and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  Date dates[DATE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < DATE_COUNT; ++i) {
    dates[i].year = 1900u + ((seed * 7u + (uint32_t)i * 11u) % 250u);
    dates[i].month = ((seed + (uint32_t)i * 5u) % 12u) + 1u;
    dates[i].day = ((seed + (uint32_t)i * 3u) % 28u) + 1u;
  }

  uint32_t first_year = dates[0].year;
  uint32_t first_month = dates[0].month;
  uint32_t first_day = dates[0].day;
  uint32_t checksum =
      zeller_gregorian_branch(first_year, first_month, first_day) ^
      (zeller_gregorian_branchless(first_year, first_month, first_day) << 1u) ^
      (zeller_gregorian_iso_monday_based(first_year, first_month, first_day)
       << 2u) ^
      (zeller_julian_branch(first_year, first_month, first_day) << 3u) ^
      (zeller_sakamoto_lookup_table(first_year, first_month, first_day) << 4u) ^
      zeller_gauss_lookup_table(first_year, first_month, first_day) ^
      zeller_schwerdtfeger(first_year, first_month, first_day) ^
      zeller_key_value_method(first_year, first_month, first_day) ^
      zeller_month_switch(first_year, first_month, first_day) ^
      zeller_friday13_count(first_year) ^ zeller_batch_dates(dates, DATE_COUNT);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
