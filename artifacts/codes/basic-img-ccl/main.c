// @esw loop signed array char enum static_local
#include <stddef.h>
#include <stdint.h>

/*
 * Returns the root of x by walking parent links without any compression.
 */
uint32_t disjoint_set_find_naive(const uint32_t *parent, uint32_t x) {
  while (parent[x] != x) {
    x = parent[x];
  }

  return x;
}

/*
 * Returns the root of x and points every node on the path directly at that
 * root.
 */
uint32_t disjoint_set_find_with_compression(uint32_t *parent, uint32_t x) {
  uint32_t root = x;

  while (parent[root] != root) {
    root = parent[root];
  }

  while (parent[x] != root) {
    uint32_t next_node = parent[x];

    parent[x] = root;
    x = next_node;
  }

  return root;
}

/*
 * Returns the root of x and halves the path length on the way up.
 */
uint32_t disjoint_set_find_with_halving(uint32_t *parent, uint32_t x) {
  while (parent[x] != x) {
    parent[x] = parent[parent[x]];
    x = parent[x];
  }

  return x;
}

/*
 * Merges the sets containing a and b, attaching the larger root under the
 * smaller one.
 */
static void union_disjoint_sets(uint32_t *parent, uint32_t a, uint32_t b) {
  uint32_t root_a = disjoint_set_find_with_compression(parent, a);
  uint32_t root_b = disjoint_set_find_with_compression(parent, b);

  if (root_a < root_b) {
    parent[root_b] = root_a;
  } else if (root_b < root_a) {
    parent[root_a] = root_b;
  }
}

/*
 * Labels foreground pixels with a two-pass scan using four-connectivity.
 * Returns the label count.
 */
uint32_t label_components_two_pass_four_connected(const uint8_t *image,
                                                  uint32_t *labels,
                                                  size_t width, size_t height,
                                                  uint32_t *parent,
                                                  size_t parent_capacity) {
  uint32_t next_label = 1u;

  parent[0] = 0u;

  for (size_t y = 0; y < height; ++y) {
    for (size_t x = 0; x < width; ++x) {
      size_t pixel_index = y * width + x;

      if (image[pixel_index] == 0u) {
        labels[pixel_index] = 0u;
        continue;
      }

      uint32_t upper_label = y > 0u ? labels[(y - 1u) * width + x] : 0u;
      uint32_t left_label = x > 0u ? labels[pixel_index - 1u] : 0u;

      if (upper_label == 0u && left_label == 0u &&
          next_label < parent_capacity) {
        parent[next_label] = next_label;
        labels[pixel_index] = next_label++;
      } else if (upper_label != 0u && left_label == 0u) {
        labels[pixel_index] = upper_label;
      } else if (upper_label == 0u && left_label != 0u) {
        labels[pixel_index] = left_label;
      } else {
        uint32_t minimum_label =
            upper_label < left_label ? upper_label : left_label;

        labels[pixel_index] = minimum_label;
        union_disjoint_sets(parent, upper_label, left_label);
      }
    }
  }

  for (size_t i = 0; i < width * height; ++i) {
    if (labels[i] != 0u) {
      labels[i] = disjoint_set_find_with_compression(parent, labels[i]);
    }
  }

  return next_label - 1u;
}

/*
 * Labels foreground pixels with a two-pass scan using eight-connectivity.
 * Returns the label count.
 */
uint32_t label_components_two_pass_eight_connected(const uint8_t *image,
                                                   uint32_t *labels,
                                                   size_t width, size_t height,
                                                   uint32_t *parent,
                                                   size_t parent_capacity) {
  uint32_t next_label = 1u;

  parent[0] = 0u;

  for (size_t y = 0; y < height; ++y) {
    for (size_t x = 0; x < width; ++x) {
      size_t pixel_index = y * width + x;

      if (image[pixel_index] == 0u) {
        labels[pixel_index] = 0u;
        continue;
      }

      uint32_t neighbor_labels[4] = {
          (y > 0u && x > 0u) ? labels[(y - 1u) * width + x - 1u] : 0u,
          y > 0u ? labels[(y - 1u) * width + x] : 0u,
          (y > 0u && x + 1u < width) ? labels[(y - 1u) * width + x + 1u] : 0u,
          x > 0u ? labels[pixel_index - 1u] : 0u};
      uint32_t smallest_label = 0u;

      for (size_t k = 0; k < 4u; ++k) {
        if (neighbor_labels[k] != 0u &&
            (smallest_label == 0u || neighbor_labels[k] < smallest_label)) {
          smallest_label = neighbor_labels[k];
        }
      }

      if (smallest_label == 0u && next_label < parent_capacity) {
        parent[next_label] = next_label;
        labels[pixel_index] = next_label++;
      } else {
        labels[pixel_index] = smallest_label;

        for (size_t k = 0; k < 4u; ++k) {
          if (neighbor_labels[k] != 0u) {
            union_disjoint_sets(parent, smallest_label, neighbor_labels[k]);
          }
        }
      }
    }
  }

  for (size_t i = 0; i < width * height; ++i) {
    if (labels[i] != 0u) {
      labels[i] = disjoint_set_find_with_halving(parent, labels[i]);
    }
  }

  return next_label - 1u;
}

/*
 * Labels foreground pixels with a two-pass scan that walks row pointers.
 * Returns the label count.
 */
uint32_t label_components_two_pass_pointer_walk(const uint8_t *image,
                                                uint32_t *labels, size_t width,
                                                size_t height, uint32_t *parent,
                                                size_t parent_capacity) {
  uint32_t next_label = 1u;

  parent[0] = 0u;

  for (size_t y = 0; y < height; ++y) {
    const uint8_t *source_row = image + y * width;
    uint32_t *current_row = labels + y * width;
    const uint32_t *previous_row = y > 0u ? current_row - width : NULL;

    for (size_t x = 0; x < width; ++x) {
      if (source_row[x] == 0u) {
        current_row[x] = 0u;
        continue;
      }

      uint32_t upper_label = previous_row != NULL ? previous_row[x] : 0u;
      uint32_t left_label = x > 0u ? current_row[x - 1u] : 0u;

      if (upper_label == 0u && left_label == 0u &&
          next_label < parent_capacity) {
        parent[next_label] = next_label;
        current_row[x] = next_label++;
      } else if (upper_label == 0u) {
        current_row[x] = left_label;
      } else if (left_label == 0u) {
        current_row[x] = upper_label;
      } else {
        current_row[x] = upper_label < left_label ? upper_label : left_label;
        union_disjoint_sets(parent, upper_label, left_label);
      }
    }
  }

  for (size_t i = 0; i < width * height; ++i) {
    if (labels[i] != 0u) {
      labels[i] = disjoint_set_find_naive(parent, labels[i]);
    }
  }

  return next_label - 1u;
}

/*
 * Labels connected foreground regions with a breadth-first search over four
 * neighbors. Returns the label count.
 */
uint32_t label_components_bfs_queue_four_connected(const uint8_t *image,
                                                   uint32_t *labels,
                                                   size_t width, size_t height,
                                                   size_t *traversal_buffer,
                                                   size_t queue_capacity) {
  for (size_t i = 0; i < width * height; ++i) {
    labels[i] = 0u;
  }

  uint32_t label = 0u;

  for (size_t start_y = 0; start_y < height; ++start_y) {
    for (size_t start_x = 0; start_x < width; ++start_x) {
      size_t start = start_y * width + start_x;

      if (image[start] == 0u || labels[start] != 0u) {
        continue;
      }

      label += 1u;

      size_t head = 0u;
      size_t tail = 0u;

      labels[start] = label;
      traversal_buffer[tail++] = start;

      while (head < tail && tail < queue_capacity) {
        size_t current_index = traversal_buffer[head++];
        size_t current_x = current_index % width;
        size_t current_y = current_index / width;

        if (current_x > 0u && image[current_index - 1u] != 0u &&
            labels[current_index - 1u] == 0u && tail < queue_capacity) {
          labels[current_index - 1u] = label;
          traversal_buffer[tail++] = current_index - 1u;
        }

        if (current_x + 1u < width && image[current_index + 1u] != 0u &&
            labels[current_index + 1u] == 0u && tail < queue_capacity) {
          labels[current_index + 1u] = label;
          traversal_buffer[tail++] = current_index + 1u;
        }

        if (current_y > 0u && image[current_index - width] != 0u &&
            labels[current_index - width] == 0u && tail < queue_capacity) {
          labels[current_index - width] = label;
          traversal_buffer[tail++] = current_index - width;
        }

        if (current_y + 1u < height && image[current_index + width] != 0u &&
            labels[current_index + width] == 0u && tail < queue_capacity) {
          labels[current_index + width] = label;
          traversal_buffer[tail++] = current_index + width;
        }
      }
    }
  }

  return label;
}

/*
 * Labels connected foreground regions with a depth-first search over four
 * neighbors. Returns the label count.
 */
uint32_t label_components_dfs_stack_four_connected(const uint8_t *image,
                                                   uint32_t *labels,
                                                   size_t width, size_t height,
                                                   size_t *traversal_buffer,
                                                   size_t stack_capacity) {
  for (size_t i = 0; i < width * height; ++i) {
    labels[i] = 0u;
  }

  uint32_t label = 0u;

  for (size_t i = 0; i < width * height; ++i) {
    if (image[i] == 0u || labels[i] != 0u) {
      continue;
    }

    label += 1u;

    size_t stack_top = 0u;

    labels[i] = label;
    traversal_buffer[stack_top++] = i;

    while (stack_top > 0u) {
      size_t current_index = traversal_buffer[--stack_top];
      size_t current_x = current_index % width;
      size_t current_y = current_index / width;

      if (current_x > 0u && image[current_index - 1u] != 0u &&
          labels[current_index - 1u] == 0u && stack_top < stack_capacity) {
        labels[current_index - 1u] = label;
        traversal_buffer[stack_top++] = current_index - 1u;
      }

      if (current_x + 1u < width && image[current_index + 1u] != 0u &&
          labels[current_index + 1u] == 0u && stack_top < stack_capacity) {
        labels[current_index + 1u] = label;
        traversal_buffer[stack_top++] = current_index + 1u;
      }

      if (current_y > 0u && image[current_index - width] != 0u &&
          labels[current_index - width] == 0u && stack_top < stack_capacity) {
        labels[current_index - width] = label;
        traversal_buffer[stack_top++] = current_index - width;
      }

      if (current_y + 1u < height && image[current_index + width] != 0u &&
          labels[current_index + width] == 0u && stack_top < stack_capacity) {
        labels[current_index + width] = label;
        traversal_buffer[stack_top++] = current_index + width;
      }
    }
  }

  return label;
}

/*
 * Labels connected foreground regions with a depth-first search over eight
 * neighbors. Returns the label count.
 */
uint32_t label_components_dfs_stack_eight_connected(const uint8_t *image,
                                                    uint32_t *labels,
                                                    size_t width, size_t height,
                                                    size_t *traversal_buffer,
                                                    size_t stack_capacity) {
  static const int32_t neighbor_dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
  static const int32_t neighbor_dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};

  for (size_t i = 0; i < width * height; ++i) {
    labels[i] = 0u;
  }

  uint32_t label = 0u;

  for (size_t i = 0; i < width * height; ++i) {
    if (image[i] == 0u || labels[i] != 0u) {
      continue;
    }

    label += 1u;

    size_t stack_top = 0u;

    labels[i] = label;
    traversal_buffer[stack_top++] = i;

    while (stack_top > 0u) {
      size_t current_index = traversal_buffer[--stack_top];
      int32_t current_x = (int32_t)(current_index % width);
      int32_t current_y = (int32_t)(current_index / width);

      for (size_t k = 0; k < 8u; ++k) {
        int32_t next_x = current_x + neighbor_dx[k];
        int32_t next_y = current_y + neighbor_dy[k];

        if (next_x >= 0 && next_y >= 0 && (size_t)next_x < width &&
            (size_t)next_y < height) {
          size_t neighbor_index = (size_t)next_y * width + (size_t)next_x;

          if (image[neighbor_index] != 0u && labels[neighbor_index] == 0u &&
              stack_top < stack_capacity) {
            labels[neighbor_index] = label;
            traversal_buffer[stack_top++] = neighbor_index;
          }
        }
      }
    }
  }

  return label;
}

/*
 * Labels foreground runs row by row and merges runs that touch the row above.
 * Returns the label count.
 */
uint32_t label_components_run_length_scan(const uint8_t *image,
                                          uint32_t *labels, size_t width,
                                          size_t height, uint32_t *parent,
                                          size_t parent_capacity) {
  for (size_t i = 0; i < width * height; ++i) {
    labels[i] = 0u;
  }

  uint32_t next_label = 1u;

  parent[0] = 0u;

  for (size_t y = 0; y < height; ++y) {
    size_t x = 0u;

    while (x < width) {
      while (x < width && image[y * width + x] == 0u) {
        x += 1u;
      }

      if (x >= width) {
        break;
      }

      size_t run_start = x;
      uint32_t run_label = 0u;

      while (x < width && image[y * width + x] != 0u) {
        if (y > 0u && labels[(y - 1u) * width + x] != 0u) {
          uint32_t upper_label = labels[(y - 1u) * width + x];

          if (run_label == 0u) {
            run_label = upper_label;
          } else {
            union_disjoint_sets(parent, run_label, upper_label);
          }
        }

        x += 1u;
      }

      if (run_label == 0u && next_label < parent_capacity) {
        parent[next_label] = next_label;
        run_label = next_label++;
      }

      for (size_t run_x = run_start; run_x < x; ++run_x) {
        labels[y * width + run_x] = run_label;
      }
    }
  }

  for (size_t i = 0; i < width * height; ++i) {
    if (labels[i] != 0u) {
      labels[i] = disjoint_set_find_with_compression(parent, labels[i]);
    }
  }

  return next_label - 1u;
}

/*
 * Renumbers the labels from 1 in order of first appearance. Returns the number
 * of distinct labels.
 */
uint32_t relabel_components_sequential(uint32_t *labels, size_t count,
                                       uint32_t *remap, size_t remap_capacity) {
  for (size_t i = 0; i < remap_capacity; ++i) {
    remap[i] = 0u;
  }

  uint32_t next_id = 1u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t old_label = labels[i];

    if (old_label == 0u || old_label >= remap_capacity) {
      continue;
    }

    if (remap[old_label] == 0u) {
      remap[old_label] = next_id++;
    }

    labels[i] = remap[old_label];
  }

  return next_id - 1u;
}

/*
 * Counts the pixels in each label and returns the largest area.
 */
uint32_t find_largest_component_area(const uint32_t *labels, size_t count,
                                     uint32_t *areas, size_t area_capacity) {
  for (size_t i = 0; i < area_capacity; ++i) {
    areas[i] = 0u;
  }

  uint32_t largest_area = 0u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t label = labels[i];

    if (label != 0u && label < area_capacity) {
      areas[label] += 1u;

      if (areas[label] > largest_area) {
        largest_area = areas[label];
      }
    }
  }

  return largest_area;
}

/*
 * Labels a generated image with every method, relabels the result, and returns
 * an exit code.
 */
int main(int argc, char **argv) {
  enum {
    IMAGE_WIDTH = 12,
    IMAGE_HEIGHT = 12,
    PIXEL_COUNT = IMAGE_WIDTH * IMAGE_HEIGHT
  };

  uint8_t image[PIXEL_COUNT];
  uint32_t labels[PIXEL_COUNT];
  uint32_t parent[PIXEL_COUNT + 1];
  uint32_t remap[PIXEL_COUNT + 1];
  size_t traversal_buffer[PIXEL_COUNT];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);

  for (size_t y = 0; y < IMAGE_HEIGHT; ++y) {
    for (size_t x = 0; x < IMAGE_WIDTH; ++x) {
      uint32_t value = (uint32_t)((x * 5u + y * 3u + seed) % 7u);

      image[y * IMAGE_WIDTH + x] = value < 3u ? 1u : 0u;
    }
  }

  uint32_t sum = 0u;

  sum += label_components_two_pass_four_connected(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, parent, PIXEL_COUNT + 1);
  sum += relabel_components_sequential(labels, PIXEL_COUNT, remap,
                                       PIXEL_COUNT + 1);
  sum +=
      find_largest_component_area(labels, PIXEL_COUNT, remap, PIXEL_COUNT + 1);
  sum += label_components_two_pass_eight_connected(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, parent, PIXEL_COUNT + 1);
  sum += label_components_two_pass_pointer_walk(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, parent, PIXEL_COUNT + 1);
  sum += label_components_bfs_queue_four_connected(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, traversal_buffer, PIXEL_COUNT);
  sum += label_components_dfs_stack_four_connected(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, traversal_buffer, PIXEL_COUNT);
  sum += label_components_dfs_stack_eight_connected(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, traversal_buffer, PIXEL_COUNT);
  sum += label_components_run_length_scan(
      image, labels, IMAGE_WIDTH, IMAGE_HEIGHT, parent, PIXEL_COUNT + 1);
  sum += disjoint_set_find_naive(parent, 1u);
  sum += disjoint_set_find_with_compression(parent, 1u);
  sum += disjoint_set_find_with_halving(parent, 1u);

  for (size_t i = 0; i < PIXEL_COUNT; ++i) {
    sum += labels[i];
  }

  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
