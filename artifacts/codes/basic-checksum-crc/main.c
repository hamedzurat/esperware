// @esw loop array static_local bits
#include <stddef.h>
#include <stdint.h>

#define TABLE_SIZE 256u
#define SLICE_COUNT 4u
#define DATA_SIZE 64u
#define CRC8_POLYNOMIAL 0x07u
#define CRC16_INITIAL_VALUE 0xffffu
#define CRC16_CCITT_POLYNOMIAL 0x1021u
#define CRC16_MODBUS_REFLECTED_POLYNOMIAL 0xa001u
#define CRC32_INITIAL_VALUE 0xffffffffu
#define CRC32_REFLECTED_POLYNOMIAL 0xedb88320u
#define SEED_ARGV_MULTIPLIER 11u
#define SEED_BYTE_STEP 19u
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes CRC-8 bit by bit, most significant bit first, with the given
 * polynomial. Returns the 8-bit checksum.
 */
uint8_t crc8_bitwise_msb(const uint8_t *data, size_t length,
                         uint8_t polynomial) {
  uint8_t crc = 0u;

  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      if ((crc & 0x80u) != 0u) {
        crc = (uint8_t)((crc << 1u) ^ polynomial);
      } else {
        crc = (uint8_t)(crc << 1u);
      }
    }
  }

  return crc;
}

/*
 * Fills a 256-entry table with CRC-8 values for every byte, using the given
 * polynomial. Returns nothing.
 */
void crc8_table_init(uint8_t table[TABLE_SIZE], uint8_t polynomial) {
  for (uint32_t i = 0; i < TABLE_SIZE; ++i) {
    uint8_t table_entry = (uint8_t)i;

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      table_entry = (table_entry & 0x80u)
                        ? (uint8_t)((table_entry << 1u) ^ polynomial)
                        : (uint8_t)(table_entry << 1u);
    }

    table[i] = table_entry;
  }
}

/*
 * Computes CRC-8 one byte at a time using a precomputed table.
 * Returns the 8-bit checksum.
 */
uint8_t crc8_table_lookup(const uint8_t *data, size_t length,
                          const uint8_t table[TABLE_SIZE]) {
  uint8_t crc = 0u;

  for (size_t i = 0; i < length; ++i) {
    crc = table[crc ^ data[i]];
  }

  return crc;
}

/*
 * Computes CRC-16/CCITT bit by bit, starting from CRC16_INITIAL_VALUE.
 * Returns the 16-bit checksum.
 */
uint16_t crc16_ccitt_bitwise(const uint8_t *data, size_t length) {
  uint16_t crc = CRC16_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc ^= (uint16_t)((uint16_t)data[i] << 8u);

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      uint16_t mask = (uint16_t)(0u - (uint32_t)((crc >> 15u) & 1u));

      crc = (uint16_t)(((uint32_t)crc << 1u) ^ (CRC16_CCITT_POLYNOMIAL & mask));
    }
  }

  return crc;
}

/*
 * Computes CRC-16/MODBUS bit by bit using the reflected polynomial, starting
 * from CRC16_INITIAL_VALUE. Returns the 16-bit checksum.
 */
uint16_t crc16_modbus_bitwise(const uint8_t *data, size_t length) {
  uint16_t crc = CRC16_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      uint16_t mask = (uint16_t)(0u - (uint32_t)(crc & 1u));

      crc =
          (uint16_t)((crc >> 1u) ^ (CRC16_MODBUS_REFLECTED_POLYNOMIAL & mask));
    }
  }

  return crc;
}

/*
 * Fills a 256-entry table with reflected CRC-16 values for every byte.
 * Returns nothing.
 */
void crc16_table_init(uint16_t table[TABLE_SIZE],
                      uint16_t reflected_polynomial) {
  for (uint32_t i = 0; i < TABLE_SIZE; ++i) {
    uint16_t table_entry = (uint16_t)i;

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      table_entry = (table_entry & 1u)
                        ? (uint16_t)((table_entry >> 1u) ^ reflected_polynomial)
                        : (uint16_t)(table_entry >> 1u);
    }

    table[i] = table_entry;
  }
}

/*
 * Computes CRC-16 one byte at a time using a precomputed table, starting from
 * CRC16_INITIAL_VALUE. Returns the 16-bit checksum.
 */
uint16_t crc16_table_lookup(const uint8_t *data, size_t length,
                            const uint16_t table[TABLE_SIZE]) {
  uint16_t crc = CRC16_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc = (uint16_t)((crc >> 8u) ^ table[(crc ^ data[i]) & 0xffu]);
  }

  return crc;
}

/*
 * Computes reflected CRC-32 bit by bit, starting from CRC32_INITIAL_VALUE.
 * Returns the final 32-bit checksum.
 */
uint32_t crc32_bitwise_reflected(const uint8_t *data, size_t length) {
  uint32_t crc = CRC32_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      uint32_t mask = 0u - (crc & 1u);

      crc = (crc >> 1u) ^ (CRC32_REFLECTED_POLYNOMIAL & mask);
    }
  }

  return ~crc;
}

/*
 * Computes reflected CRC-32 one nibble at a time using a 16-entry table.
 * Returns the final 32-bit checksum.
 */
uint32_t crc32_nibble_lookup(const uint8_t *data, size_t length) {
  static const uint32_t nibble_table[16] = {
      0x00000000u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu,
      0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
      0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu,
      0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu};
  uint32_t crc = CRC32_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc = nibble_table[(crc ^ data[i]) & 0xfu] ^ (crc >> 4u);
    crc = nibble_table[(crc ^ (data[i] >> 4u)) & 0xfu] ^ (crc >> 4u);
  }

  return ~crc;
}

/*
 * Fills a 256-entry table with reflected CRC-32 values for every byte.
 * Returns nothing.
 */
void crc32_table_init(uint32_t table[TABLE_SIZE],
                      uint32_t reflected_polynomial) {
  for (uint32_t i = 0; i < TABLE_SIZE; ++i) {
    uint32_t table_entry = i;

    for (uint32_t bit_index = 0; bit_index < 8u; ++bit_index) {
      table_entry = (table_entry & 1u)
                        ? ((table_entry >> 1u) ^ reflected_polynomial)
                        : (table_entry >> 1u);
    }

    table[i] = table_entry;
  }
}

/*
 * Computes reflected CRC-32 one byte at a time using a precomputed table.
 * Returns the final 32-bit checksum.
 */
uint32_t crc32_table_lookup(const uint8_t *data, size_t length,
                            const uint32_t table[TABLE_SIZE]) {
  uint32_t crc = CRC32_INITIAL_VALUE;

  for (size_t i = 0; i < length; ++i) {
    crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8u);
  }

  return ~crc;
}

/*
 * Fills SLICE_COUNT consecutive 256-entry tables, where each table extends the
 * previous one by one byte. Returns nothing.
 */
void crc32_slice_by_four_init(uint32_t *slice_tables,
                              const uint32_t base_table[TABLE_SIZE]) {
  for (uint32_t i = 0; i < TABLE_SIZE; ++i) {
    slice_tables[i] = base_table[i];
  }

  for (uint32_t slice_index = 1u; slice_index < SLICE_COUNT; ++slice_index) {
    for (uint32_t i = 0; i < TABLE_SIZE; ++i) {
      uint32_t previous_table_entry =
          slice_tables[(slice_index - 1u) * TABLE_SIZE + i];

      slice_tables[slice_index * TABLE_SIZE + i] =
          (previous_table_entry >> 8u) ^
          base_table[previous_table_entry & 0xffu];
    }
  }
}

/*
 * Computes reflected CRC-32 four bytes at a time using the slice tables.
 * Returns the final 32-bit checksum.
 */
uint32_t crc32_slice_by_four_lookup(const uint8_t *data, size_t length,
                                    const uint32_t *slice_tables) {
  uint32_t crc = CRC32_INITIAL_VALUE;
  size_t i = 0;

  for (; i + 4u <= length; i += 4u) {
    uint32_t word = (uint32_t)data[i] | ((uint32_t)data[i + 1u] << 8u) |
                    ((uint32_t)data[i + 2u] << 16u) |
                    ((uint32_t)data[i + 3u] << 24u);

    crc ^= word;
    crc = slice_tables[3u * TABLE_SIZE + (crc & 0xffu)] ^
          slice_tables[2u * TABLE_SIZE + ((crc >> 8u) & 0xffu)] ^
          slice_tables[1u * TABLE_SIZE + ((crc >> 16u) & 0xffu)] ^
          slice_tables[0u * TABLE_SIZE + ((crc >> 24u) & 0xffu)];
  }

  for (; i < length; ++i) {
    crc = slice_tables[(crc ^ data[i]) & 0xffu] ^ (crc >> 8u);
  }

  return ~crc;
}

int main(int argc, char **argv) {
  uint8_t data[DATA_SIZE];
  uint8_t table_8bit[TABLE_SIZE];
  uint16_t table_16bit[TABLE_SIZE];
  uint32_t table_32bit[TABLE_SIZE];
  uint32_t slice_tables[SLICE_COUNT * TABLE_SIZE];
  uint32_t seed = (uint32_t)argc +
                  (uint32_t)(unsigned char)argv[0][0] * SEED_ARGV_MULTIPLIER;

  for (size_t i = 0; i < DATA_SIZE; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * SEED_BYTE_STEP) & 0xffu);
  }

  crc8_table_init(table_8bit, CRC8_POLYNOMIAL);
  crc16_table_init(table_16bit, CRC16_MODBUS_REFLECTED_POLYNOMIAL);
  crc32_table_init(table_32bit, CRC32_REFLECTED_POLYNOMIAL);
  crc32_slice_by_four_init(slice_tables, table_32bit);

  uint32_t result_checksum = 0u;

  result_checksum ^= crc8_bitwise_msb(data, DATA_SIZE, CRC8_POLYNOMIAL);
  result_checksum ^= crc8_table_lookup(data, DATA_SIZE, table_8bit);
  result_checksum ^= crc16_ccitt_bitwise(data, DATA_SIZE);
  result_checksum ^= crc16_modbus_bitwise(data, DATA_SIZE);
  result_checksum ^= crc16_table_lookup(data, DATA_SIZE, table_16bit);
  result_checksum ^= crc32_bitwise_reflected(data, DATA_SIZE);
  result_checksum ^= crc32_nibble_lookup(data, DATA_SIZE);
  result_checksum ^= crc32_table_lookup(data, DATA_SIZE, table_32bit);
  result_checksum ^= crc32_slice_by_four_lookup(data, DATA_SIZE, slice_tables);

  return (int)((result_checksum ^ (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
