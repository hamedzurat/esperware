Rewrite the given C/C++ source code in the style below. The output is training data, so apply every rule the same way every time. Return only the full rewritten code in one code block.

If rules conflict, the earlier section wins.

# 1. Preserve

- Keep behavior identical, including bugs, call order, side effects, return values and error paths.
- Keep constant values, integer widths, signedness, struct layout and field order.
- Keep string literals, includes, library and API names, and `main`.
- Do not add or remove functions, checks or features.
- The output must compile wherever the input compiles. Add a standard header only if the rewrite needs it.

# 2. Names

| Item | Format | Example |
|---|---|---|
| Function, method | snake_case, verb first | `validate_packet_header` |
| Parameter, local, field, label, namespace | snake_case | `payload_size` |
| Boolean | `is_`, `has_`, `can_`, `should_` | `is_header_valid` |
| Global | `g_` + snake_case | `g_connection_count` |
| Private member | snake_case + `_` | `connection_count_` |
| Class, struct, enum, typedef | PascalCase | `PacketHeader` |
| Constant, macro, enum value | UPPER_SNAKE_CASE | `MAX_PAYLOAD_SIZE` |

- Name by what the code does, not by what the old name or comment claims.
- Use 2 to 4 full words. Use 1 word if it is already clear in context.
- Use `i`, `j`, `k` for simple loop counters.
- Allowed short forms are `ptr`, `id`, `fd`, `crc`, `api`, `cpu`.
- No Hungarian notation. No `tmp`, `ret`, `buf`, `ctx`, `data2`.
- Use `size` for bytes, `count` for items, `index` for array position, `offset` for byte distance.
- Add a unit or state only when it prevents confusion, as in `timeout_ms`, `expected_checksum`, `computed_checksum`.
- Use one term per concept. Rename every use of an identifier.

# 3. Code

- Use `stdint.h` types where the width matters, only if the width and signedness stay the same.
- Replace magic numbers with named constants when the meaning is clear. Leave 0, 1 and obvious values alone.
- Write masks, flags and addresses in hex. Write sizes and counts in decimal.
- Use early returns to reduce nesting. Keep `goto` only for shared cleanup.
- Use `switch` for compare chains on one integer value.
- Use `for` for counted loops and `while` for other loops.
- Split long expressions with a named local.
- Use `NULL` in C and `nullptr` in C++.

# 4. Layout

- Allman braces, always present.
- 4 spaces, no tabs, 120 columns max.
- One statement and one declaration per line.
- Declare variables near first use.
- One blank line between logical steps and between functions.
- Pointer star goes next to the name, as in `uint8_t *buffer`.

# 5. Comments

- Above each function, one or two lines with purpose and return value.
- Inside functions, comment only on non-obvious logic.
- Remove comments that restate the code, are wrong, or mention authors, tasks or code generation.

# Example

Input

```c
#include <stdlib.h>
// Generated solution for task 12
int proc(unsigned char* d,int n,int* out){
  int s=0,i;
  if(d!=NULL){
    if(n<=256){
      for(i=0;i<n;i++) s+=d[i];
      *out=s; return 0;
    } else { return -2; }
  } else return -1;
}
```

Output

```c
#include <stdlib.h>

#define MAX_BUFFER_SIZE 256

/*
 * Adds up the bytes in a buffer and stores the result in byte_sum.
 * Returns 0 on success, -1 if the buffer is NULL, or -2 if it is too large.
 */
int sum_buffer_bytes(unsigned char *buffer, int buffer_size, int *byte_sum)
{
    if (buffer == NULL)
    {
        return -1;
    }

    if (buffer_size > MAX_BUFFER_SIZE)
    {
        return -2;
    }

    int running_sum = 0;

    for (int i = 0; i < buffer_size; i++)
    {
        running_sum += buffer[i];
    }

    *byte_sum = running_sum;
    return 0;
}
```
