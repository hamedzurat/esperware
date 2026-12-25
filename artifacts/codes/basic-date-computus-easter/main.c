// @esw loop signed char struct bits
#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t month;
  uint32_t day;
} EasterDate;

/*
 * Computes Easter Sunday with the Meeus/Jones/Butcher algorithm.
 * Returns the month and day of Easter.
 */
EasterDate easter_meeus_jones_butcher(uint32_t year) {
  uint32_t golden_index = year % 19u;
  uint32_t century = year / 100u;
  uint32_t year_in_century = year % 100u;
  uint32_t century_quarter = century / 4u;
  uint32_t century_remainder = century % 4u;
  uint32_t moon_correction = (century + 8u) / 25u;
  uint32_t solar_correction = (century - moon_correction + 1u) / 3u;
  uint32_t paschal_moon_index = (19u * golden_index + century -
                                 century_quarter - solar_correction + 15u) %
                                30u;
  uint32_t year_quarter = year_in_century / 4u;
  uint32_t year_remainder = year_in_century % 4u;
  uint32_t weekday_offset = (32u + 2u * century_remainder + 2u * year_quarter -
                             paschal_moon_index - year_remainder) %
                            7u;
  uint32_t anomaly_correction =
      (golden_index + 11u * paschal_moon_index + 22u * weekday_offset) / 451u;
  uint32_t day_sum =
      paschal_moon_index + weekday_offset + 114u - 7u * anomaly_correction;
  EasterDate easter_date = {day_sum / 31u, (day_sum % 31u) + 1u};

  return easter_date;
}

/*
 * Computes Easter Sunday with Gauss's algorithm for the Gregorian calendar.
 * Returns the month and day of Easter.
 */
EasterDate easter_gauss_gregorian(uint32_t year) {
  uint32_t golden_index = year % 19u;
  uint32_t year_mod_4 = year % 4u;
  uint32_t year_mod_7 = year % 7u;
  uint32_t century = year / 100u;
  uint32_t moon_correction = (13u + 8u * century) / 25u;
  uint32_t century_quarter = century / 4u;
  uint32_t moon_constant =
      (15u + century - moon_correction - century_quarter) % 30u;
  uint32_t solar_constant = (4u + century - century_quarter) % 7u;
  uint32_t days_to_full_moon = (19u * golden_index + moon_constant) % 30u;
  uint32_t days_to_sunday = (2u * year_mod_4 + 4u * year_mod_7 +
                             6u * days_to_full_moon + solar_constant) %
                            7u;
  uint32_t day_of_month = 22u + days_to_full_moon + days_to_sunday;
  uint32_t month = 3u;

  if (day_of_month > 31u) {
    month = 4u;
    day_of_month = days_to_full_moon + days_to_sunday - 9u;

    if (days_to_full_moon == 29u && days_to_sunday == 6u) {
      day_of_month = 19u;
    } else if (days_to_full_moon == 28u && days_to_sunday == 6u &&
               (11u * moon_constant + 11u) % 30u < 19u) {
      day_of_month = 18u;
    }
  }

  EasterDate easter_date = {month, day_of_month};

  return easter_date;
}

/*
 * Computes Easter Sunday with Gauss's algorithm for the Julian calendar.
 * Returns the month and day of Easter.
 */
EasterDate easter_gauss_julian(uint32_t year) {
  uint32_t year_mod_4 = year % 4u;
  uint32_t year_mod_7 = year % 7u;
  uint32_t golden_index = year % 19u;
  uint32_t days_to_full_moon = (19u * golden_index + 15u) % 30u;
  uint32_t days_to_sunday =
      (2u * year_mod_4 + 4u * year_mod_7 + 6u * days_to_full_moon + 6u) % 7u;
  uint32_t days_after_march_21 = days_to_full_moon + days_to_sunday;
  EasterDate easter_date = {
      days_after_march_21 <= 9u ? 3u : 4u,
      days_after_march_21 <= 9u ? (22u + days_after_march_21)
                                : (days_after_march_21 - 9u),
  };

  return easter_date;
}

/*
 * Computes Easter Sunday with Knuth's algorithm for the Gregorian calendar.
 * Returns the month and day of Easter.
 */
EasterDate easter_knuth_gregorian(uint32_t year) {
  uint32_t golden_number = (year % 19u) + 1u;
  uint32_t century = (year / 100u) + 1u;
  uint32_t solar_correction = (3u * century) / 4u - 12u;
  uint32_t lunar_correction = (8u * century + 5u) / 25u - 5u;
  uint32_t weekday_of_year = (5u * year) / 4u - solar_correction - 10u;
  int32_t epact_raw = (int32_t)(11u * golden_number + 20u + lunar_correction) -
                      (int32_t)solar_correction;

  epact_raw %= 30;

  if (epact_raw < 0) {
    epact_raw += 30;
  }

  uint32_t epact = (uint32_t)epact_raw;

  if ((epact == 25u && golden_number > 11u) || epact == 24u) {
    ++epact;
  }

  uint32_t paschal_day = 44u - epact;

  if (paschal_day < 21u) {
    paschal_day += 30u;
  }

  paschal_day = paschal_day + 7u - ((weekday_of_year + paschal_day) % 7u);

  EasterDate easter_date = {
      paschal_day > 31u ? 4u : 3u,
      paschal_day > 31u ? (paschal_day - 31u) : paschal_day,
  };

  return easter_date;
}

/*
 * Computes Easter Sunday with the Spencer Jones algorithm.
 * Returns the month and day of Easter.
 */
EasterDate easter_spencer_jones(uint32_t year) {
  uint32_t golden_index = year % 19u;
  uint32_t century = year / 100u;
  uint32_t year_in_century = year % 100u;
  uint32_t century_quarter = century / 4u;
  uint32_t century_remainder = century % 4u;
  uint32_t lunar_correction = (8u * century + 13u) / 25u;
  uint32_t paschal_moon_index = (19u * golden_index + century -
                                 century_quarter - lunar_correction + 15u) %
                                30u;
  uint32_t year_quarter = year_in_century / 4u;
  uint32_t year_remainder = year_in_century % 4u;
  uint32_t weekday_offset = (2u * century_remainder + 2u * year_quarter -
                             year_remainder - paschal_moon_index + 32u) %
                            7u;
  uint32_t anomaly_correction =
      (golden_index + 11u * paschal_moon_index + 19u * weekday_offset) / 433u;
  uint32_t month_number =
      (paschal_moon_index + weekday_offset + 90u - 7u * anomaly_correction) /
      25u;
  uint32_t day_of_month = (paschal_moon_index + weekday_offset +
                           33u * month_number + 19u - 7u * anomaly_correction) %
                          32u;
  EasterDate easter_date = {month_number, day_of_month};

  return easter_date;
}

/*
 * Computes Easter Sunday with the Butcher table algorithm.
 * Returns the month and day of Easter.
 */
EasterDate easter_butcher_table(uint32_t year) {
  uint32_t golden_index = year % 19u;
  uint32_t century = year / 100u;
  uint32_t year_in_century = year % 100u;
  uint32_t century_quarter = century / 4u;
  uint32_t century_remainder = century % 4u;
  uint32_t moon_correction = (century + 8u) / 25u;
  uint32_t solar_correction = (century - moon_correction + 1u) / 3u;
  uint32_t paschal_moon_index = (19u * golden_index + century -
                                 century_quarter - solar_correction + 15u) %
                                30u;
  uint32_t year_quarter = year_in_century / 4u;
  uint32_t year_remainder = year_in_century % 4u;
  uint32_t weekday_offset = (32u + 2u * century_remainder + 2u * year_quarter -
                             paschal_moon_index - year_remainder) %
                            7u;
  uint32_t anomaly_correction =
      (golden_index + 11u * paschal_moon_index + 22u * weekday_offset) / 451u;
  uint32_t day_sum =
      paschal_moon_index + weekday_offset + 114u - 7u * anomaly_correction;
  EasterDate easter_date = {day_sum / 31u, (day_sum % 31u) + 1u};

  return easter_date;
}

/*
 * Computes Easter Sunday with Carter's branchless algorithm.
 * Returns the month and day of Easter.
 */
EasterDate easter_carter_branchless(uint32_t year) {
  uint32_t paschal_seed = 225u - 11u * (year % 19u);
  uint32_t days_to_full_moon = ((paschal_seed - 21u) % 30u) + 21u;
  uint32_t is_day_forty_nine = (uint32_t)(days_to_full_moon == 49u);

  days_to_full_moon -= is_day_forty_nine;

  uint32_t days_to_sunday = (year + year / 4u + days_to_full_moon + 1u) % 7u;
  uint32_t day_candidate = days_to_full_moon + 7u - days_to_sunday;
  uint32_t is_april = (uint32_t)(day_candidate >= 32u);
  uint32_t month = 3u + is_april;
  uint32_t day_of_month = day_candidate - (0x1fu & (0u - is_april));
  EasterDate easter_date = {month, day_of_month};

  return easter_date;
}

/*
 * Computes the golden number and epact, packed as golden_number << 8 | epact.
 * Returns the packed value.
 */
uint32_t easter_golden_number_epact(uint32_t year) {
  uint32_t golden_number = (year % 19u) + 1u;
  uint32_t century = (year / 100u) + 1u;
  uint32_t solar_correction = (3u * century) / 4u - 12u;
  uint32_t lunar_correction = (8u * century + 5u) / 25u - 5u;
  int32_t epact_raw = (int32_t)(11u * golden_number + 20u + lunar_correction) -
                      (int32_t)solar_correction;

  epact_raw %= 30;

  if (epact_raw < 0) {
    epact_raw += 30;
  }

  uint32_t epact = (uint32_t)epact_raw;

  if ((epact == 25u && golden_number > 11u) || epact == 24u) {
    ++epact;
  }

  return (golden_number << 8u) | epact;
}

/*
 * Computes the day of the paschal full moon with the Lilius/Clavius rule.
 * Returns the day in March, or in April when it is later than 31.
 */
uint32_t easter_lilius_clavius_paschal(uint32_t year) {
  uint32_t packed_golden_epact = easter_golden_number_epact(year);
  uint32_t epact = packed_golden_epact & 0xffu;
  uint32_t paschal_moon_day = 44u - epact;

  return paschal_moon_day < 21u ? (paschal_moon_day + 30u) : paschal_moon_day;
}

/*
 * Returns the day of the year on which Easter falls, starting from 1 for
 * January 1.
 */
uint32_t easter_to_day_of_year(uint32_t year) {
  EasterDate easter_date = easter_meeus_jones_butcher(year);
  uint32_t is_leap_year =
      (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t days_before_month =
      easter_date.month == 3u ? (59u + is_leap_year) : (90u + is_leap_year);

  return days_before_month + easter_date.day;
}

/*
 * Folds the Meeus/Jones/Butcher Easter dates for a range of years into one
 * accumulator. Returns the accumulator value.
 */
uint32_t easter_batch_range(uint32_t start_year, size_t count) {
  uint32_t accumulator = 0u;

  for (size_t i = 0u; i < count; ++i) {
    EasterDate easter_date =
        easter_meeus_jones_butcher(start_year + (uint32_t)i);

    accumulator =
        accumulator * 37u + (easter_date.month << 5u) + easter_date.day;
  }

  return accumulator;
}

/*
 * Runs every Easter variant on a generated year and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t year = 1900u + (seed * 13u) % 250u;
  EasterDate meeus_date = easter_meeus_jones_butcher(year);
  EasterDate gauss_gregorian_date = easter_gauss_gregorian(year);
  EasterDate gauss_julian_date = easter_gauss_julian(year);
  EasterDate knuth_date = easter_knuth_gregorian(year);
  EasterDate spencer_jones_date = easter_spencer_jones(year);
  EasterDate butcher_table_date = easter_butcher_table(year);
  EasterDate carter_date = easter_carter_branchless(year);
  uint32_t golden_number_epact = easter_golden_number_epact(year);
  uint32_t lilius_clavius_paschal_day = easter_lilius_clavius_paschal(year);
  uint32_t day_of_year = easter_to_day_of_year(year);
  uint32_t batch_accumulator = easter_batch_range(year, 24u);
  uint32_t checksum =
      ((meeus_date.month << 5u) | meeus_date.day) ^
      ((gauss_gregorian_date.month << 5u) | gauss_gregorian_date.day) ^
      ((gauss_julian_date.month << 5u) | gauss_julian_date.day) ^
      ((knuth_date.month << 5u) | knuth_date.day) ^
      ((spencer_jones_date.month << 5u) | spencer_jones_date.day) ^
      ((butcher_table_date.month << 5u) | butcher_table_date.day) ^
      ((carter_date.month << 5u) | carter_date.day) ^ golden_number_epact ^
      lilius_clavius_paschal_day ^ day_of_year ^ batch_accumulator;

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
