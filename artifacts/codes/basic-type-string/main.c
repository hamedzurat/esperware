// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define TEXT_BUFFER_SIZE 64
#define SMALL_BUFFER_SIZE 16
#define LETTER_COUNT 26u
#define TERMINATOR_BASE_INDEX 8u
#define TERMINATOR_INDEX_RANGE 32u
#define MODIFIED_INDEX 5
#define SMALL_CHECK_INDEX 3
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the number of characters before the terminating null, found by
 * indexing.
 */
size_t string_length_by_index(const char *string) {
  size_t length = 0;

  while (string[length] != '\0') {
    ++length;
  }

  return length;
}

/*
 * Returns the number of characters before the terminating null, found by
 * walking a pointer.
 */
size_t string_length_by_pointer(const char *string) {
  const char *cursor = string;

  while (*cursor != '\0') {
    ++cursor;
  }

  return (size_t)(cursor - string);
}

/*
 * Compares two strings byte by byte as unsigned characters.
 * Returns zero if equal, otherwise the difference of the first differing bytes.
 */
int compare_string_unsigned_bytes(const char *left, const char *right) {
  while (*left != '\0' && *left == *right) {
    ++left;
    ++right;
  }

  return (int)(unsigned char)*left - (int)(unsigned char)*right;
}

/*
 * Copies at most capacity - 1 characters and always writes the terminator.
 * Returns the number of characters copied. Requires capacity greater than zero.
 */
size_t copy_string_bounded(char *destination, size_t capacity,
                           const char *source) {
  size_t index = 0;

  while (index + 1 < capacity && source[index] != '\0') {
    destination[index] = source[index];
    ++index;
  }

  destination[index] = '\0';
  return index;
}

/*
 * Counts the characters in the string equal to wanted_char, without branching.
 * Returns the number of matching characters.
 */
uint32_t count_matching_bytes_branchless(const char *string, char wanted_char) {
  uint32_t count = 0;

  for (; *string != '\0'; ++string) {
    count += (uint32_t)(*string == wanted_char);
  }

  return count;
}

/*
 * Computes a CRC-8 with polynomial 0x07 over the characters before the
 * terminator. Returns the checksum.
 */
uint8_t compute_crc8_of_string(const char *string) {
  uint8_t crc = 0;

  for (; *string != '\0'; ++string) {
    crc ^= (uint8_t)*string;

    for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
      if ((crc & 0x80u) != 0) {
        crc = (uint8_t)((crc << 1) ^ 0x07u);
      } else {
        crc = (uint8_t)(crc << 1);
      }
    }
  }

  return crc;
}

/*
 * Runs every string helper on generated text and returns an exit code derived
 * from the results.
 */
int main(int argc, char **argv) {
  unsigned argc_unsigned = (unsigned)argc;
  unsigned key_offset = (unsigned char)argv[0][0];
  char text_buffer[TEXT_BUFFER_SIZE];

  for (unsigned i = 0; i < TEXT_BUFFER_SIZE - 1; ++i) {
    unsigned letter_index = (i * argc_unsigned + key_offset) % LETTER_COUNT;
    text_buffer[i] = (char)('a' + (int)letter_index);
  }

  text_buffer[TEXT_BUFFER_SIZE - 1] = '\0';
  text_buffer[TERMINATOR_BASE_INDEX + argc_unsigned % TERMINATOR_INDEX_RANGE] =
      '\0';

  char modified_text[TEXT_BUFFER_SIZE];

  for (unsigned i = 0; i < TEXT_BUFFER_SIZE; ++i) {
    modified_text[i] = text_buffer[i];
  }

  modified_text[MODIFIED_INDEX] = (char)(text_buffer[MODIFIED_INDEX] + 1);

  char small_buffer[SMALL_BUFFER_SIZE];
  size_t copied_length =
      copy_string_bounded(small_buffer, sizeof small_buffer, text_buffer);

  unsigned total = 0;
  total += (unsigned)string_length_by_index(text_buffer);
  total += (unsigned)string_length_by_pointer(modified_text);
  total += (unsigned)compare_string_unsigned_bytes(text_buffer, modified_text);
  total += (unsigned)copied_length +
           (unsigned)(unsigned char)small_buffer[SMALL_CHECK_INDEX];
  total += count_matching_bytes_branchless(text_buffer, text_buffer[0]);
  total += compute_crc8_of_string(text_buffer);
  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
