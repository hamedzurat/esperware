// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

typedef struct {
  const int32_t *x;
  const int32_t *y;
  size_t count;
} PointsStructOfArrays;

typedef struct {
  int32_t cell_size;
  int32_t column_count;
  int32_t row_count;
  int32_t origin_x;
  int32_t origin_y;
} GridSpec;

/*
 * Converts a coordinate to a cell index along one axis, clamping it to the
 * first or last cell. Returns the clamped cell index.
 */
int32_t cell_coordinate_clamped(int32_t coordinate, int32_t origin,
                                int32_t cell_size, int32_t cell_count) {
  int64_t relative_coordinate = (int64_t)coordinate - (int64_t)origin;

  if (relative_coordinate <= 0) {
    return 0;
  }

  int64_t cell_index = relative_coordinate / (int64_t)cell_size;

  if (cell_index >= (int64_t)cell_count) {
    return cell_count - 1;
  }

  return (int32_t)cell_index;
}

/*
 * Converts a coordinate to a cell index along one axis, wrapping around the
 * cell count. Returns the wrapped cell index, which is never negative.
 */
int32_t cell_coordinate_wrapped(int32_t coordinate, int32_t origin,
                                int32_t cell_size, int32_t cell_count) {
  int64_t relative_coordinate = (int64_t)coordinate - (int64_t)origin;
  int64_t quotient = relative_coordinate / (int64_t)cell_size;

  if (relative_coordinate < 0 &&
      relative_coordinate % (int64_t)cell_size != 0) {
    --quotient;
  }

  int64_t wrapped_index = quotient % (int64_t)cell_count;

  if (wrapped_index < 0) {
    wrapped_index += (int64_t)cell_count;
  }

  return (int32_t)wrapped_index;
}

/*
 * Returns the bin index of a cell when bins are stored row by row.
 */
size_t bin_index_row_major(int32_t cell_x, int32_t cell_y,
                           int32_t column_count) {
  return (size_t)cell_y * (size_t)column_count + (size_t)cell_x;
}

/*
 * Returns the bin index of a cell when bins are stored column by column.
 */
size_t bin_index_col_major(int32_t cell_x, int32_t cell_y, int32_t row_count) {
  return (size_t)cell_x * (size_t)row_count + (size_t)cell_y;
}

/*
 * Hashes a cell position into a hash table slot.
 * Returns the slot, which is the hash masked by table_mask.
 */
size_t bin_hash_spatial(int32_t cell_x, int32_t cell_y, size_t table_mask) {
  uint32_t hash_x = (uint32_t)cell_x * 73856093u;
  uint32_t hash_y = (uint32_t)cell_y * 19349663u;

  return (size_t)(hash_x ^ hash_y) & table_mask;
}

/*
 * Counts the points in each bin, reading points stored as an array of structs.
 * Writes the per-bin counts into counts.
 */
void grid_count_array_of_structs(const Point2i *points, size_t count,
                                 const GridSpec *spec, uint32_t *counts) {
  for (size_t i = 0u; i < count; ++i) {
    int32_t cell_x = cell_coordinate_clamped(
        points[i].x, spec->origin_x, spec->cell_size, spec->column_count);
    int32_t cell_y = cell_coordinate_clamped(points[i].y, spec->origin_y,
                                             spec->cell_size, spec->row_count);

    ++counts[bin_index_row_major(cell_x, cell_y, spec->column_count)];
  }
}

/*
 * Counts the points in each bin, reading points stored as a struct of arrays.
 * Writes the per-bin counts into counts.
 */
void grid_count_struct_of_arrays(const PointsStructOfArrays *points,
                                 const GridSpec *spec, uint32_t *counts) {
  for (size_t i = 0u; i < points->count; ++i) {
    int32_t cell_x = cell_coordinate_clamped(
        points->x[i], spec->origin_x, spec->cell_size, spec->column_count);
    int32_t cell_y = cell_coordinate_clamped(points->y[i], spec->origin_y,
                                             spec->cell_size, spec->row_count);

    ++counts[bin_index_row_major(cell_x, cell_y, spec->column_count)];
  }
}

/*
 * Turns per-cell counts into exclusive prefix sums, storing the total after the
 * last cell. Returns the total number of points.
 */
uint32_t grid_prefix_sum_exclusive(const uint32_t *counts, uint32_t *offsets,
                                   size_t cell_count) {
  uint32_t running_sum = 0u;

  for (size_t i = 0u; i < cell_count; ++i) {
    offsets[i] = running_sum;
    running_sum += counts[i];
  }

  offsets[cell_count] = running_sum;
  return running_sum;
}

/*
 * Stores each point index in its bin's slice of indices, using offsets to find
 * where each slice starts. Uses cursor as scratch space for the next write
 * position of each bin.
 */
void grid_scatter_csr(const Point2i *points, size_t count, const GridSpec *spec,
                      const uint32_t *offsets, uint32_t *cursor,
                      uint32_t *indices) {
  size_t cell_count = (size_t)spec->column_count * (size_t)spec->row_count;

  for (size_t cell = 0u; cell < cell_count; ++cell) {
    cursor[cell] = offsets[cell];
  }

  for (size_t i = 0u; i < count; ++i) {
    int32_t cell_x = cell_coordinate_clamped(
        points[i].x, spec->origin_x, spec->cell_size, spec->column_count);
    int32_t cell_y = cell_coordinate_clamped(points[i].y, spec->origin_y,
                                             spec->cell_size, spec->row_count);
    size_t bin_index = bin_index_row_major(cell_x, cell_y, spec->column_count);

    indices[cursor[bin_index]++] = (uint32_t)i;
  }
}

/*
 * Builds per-bin linked lists of point indices, with the head of each list
 * stored in head_indices. Each point's link to the next point in its bin is
 * stored in next_indices.
 */
void grid_build_linked(const Point2i *points, size_t count,
                       const GridSpec *spec, int32_t *head_indices,
                       int32_t *next_indices) {
  size_t cell_count = (size_t)spec->column_count * (size_t)spec->row_count;

  for (size_t cell = 0u; cell < cell_count; ++cell) {
    head_indices[cell] = -1;
  }

  for (size_t i = 0u; i < count; ++i) {
    int32_t cell_x = cell_coordinate_clamped(
        points[i].x, spec->origin_x, spec->cell_size, spec->column_count);
    int32_t cell_y = cell_coordinate_clamped(points[i].y, spec->origin_y,
                                             spec->cell_size, spec->row_count);
    size_t bin_index = bin_index_row_major(cell_x, cell_y, spec->column_count);

    next_indices[i] = head_indices[bin_index];
    head_indices[bin_index] = (int32_t)i;
  }
}

/*
 * Counts the points within radius of the query by scanning the 3x3 stencil of
 * bins stored in CSR form. Returns the number of points within the radius.
 */
uint32_t grid_query_stencil_csr(const Point2i *points, const uint32_t *offsets,
                                const uint32_t *indices, const GridSpec *spec,
                                int32_t query_x, int32_t query_y,
                                int64_t radius_squared) {
  int32_t cell_x = cell_coordinate_clamped(query_x, spec->origin_x,
                                           spec->cell_size, spec->column_count);
  int32_t cell_y = cell_coordinate_clamped(query_y, spec->origin_y,
                                           spec->cell_size, spec->row_count);
  uint32_t hit_count = 0u;

  for (int32_t delta_y = -1; delta_y <= 1; ++delta_y) {
    int32_t neighbor_y = cell_y + delta_y;

    if (neighbor_y < 0 || neighbor_y >= spec->row_count) {
      continue;
    }

    for (int32_t delta_x = -1; delta_x <= 1; ++delta_x) {
      int32_t neighbor_x = cell_x + delta_x;

      if (neighbor_x < 0 || neighbor_x >= spec->column_count) {
        continue;
      }

      size_t bin_index =
          bin_index_row_major(neighbor_x, neighbor_y, spec->column_count);

      for (uint32_t k = offsets[bin_index]; k < offsets[bin_index + 1u]; ++k) {
        int64_t offset_x = (int64_t)points[indices[k]].x - (int64_t)query_x;
        int64_t offset_y = (int64_t)points[indices[k]].y - (int64_t)query_y;

        if (offset_x * offset_x + offset_y * offset_y <= radius_squared) {
          ++hit_count;
        }
      }
    }
  }

  return hit_count;
}

/*
 * Counts the points within radius of the query by scanning the 3x3 stencil of
 * bins stored as linked lists. Returns the number of points within the radius.
 */
uint32_t grid_query_stencil_linked(const Point2i *points,
                                   const int32_t *head_indices,
                                   const int32_t *next_indices,
                                   const GridSpec *spec, int32_t query_x,
                                   int32_t query_y, int64_t radius_squared) {
  int32_t cell_x = cell_coordinate_clamped(query_x, spec->origin_x,
                                           spec->cell_size, spec->column_count);
  int32_t cell_y = cell_coordinate_clamped(query_y, spec->origin_y,
                                           spec->cell_size, spec->row_count);
  uint32_t hit_count = 0u;

  for (int32_t delta_y = -1; delta_y <= 1; ++delta_y) {
    int32_t neighbor_y = cell_y + delta_y;

    if (neighbor_y < 0 || neighbor_y >= spec->row_count) {
      continue;
    }

    for (int32_t delta_x = -1; delta_x <= 1; ++delta_x) {
      int32_t neighbor_x = cell_x + delta_x;

      if (neighbor_x < 0 || neighbor_x >= spec->column_count) {
        continue;
      }

      size_t bin_index =
          bin_index_row_major(neighbor_x, neighbor_y, spec->column_count);

      for (int32_t point_index = head_indices[bin_index]; point_index != -1;
           point_index = next_indices[point_index]) {
        int64_t offset_x = (int64_t)points[point_index].x - (int64_t)query_x;
        int64_t offset_y = (int64_t)points[point_index].y - (int64_t)query_y;

        if (offset_x * offset_x + offset_y * offset_y <= radius_squared) {
          ++hit_count;
        }
      }
    }
  }

  return hit_count;
}

/*
 * Counts the points within radius of the query by checking every point.
 * Returns the number of points within the radius.
 */
uint32_t grid_query_linear(const Point2i *points, size_t count, int32_t query_x,
                           int32_t query_y, int64_t radius_squared) {
  uint32_t hit_count = 0u;

  for (size_t i = 0u; i < count; ++i) {
    int64_t offset_x = (int64_t)points[i].x - (int64_t)query_x;
    int64_t offset_y = (int64_t)points[i].y - (int64_t)query_y;

    if (offset_x * offset_x + offset_y * offset_y <= radius_squared) {
      ++hit_count;
    }
  }

  return hit_count;
}

/*
 * Runs every grid variant on the same generated points and combines their
 * results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum {
    POINT_COUNT = 48,
    COLUMN_COUNT = 8,
    ROW_COUNT = 8,
    CELL_COUNT = COLUMN_COUNT * ROW_COUNT
  };
  Point2i points[POINT_COUNT];
  int32_t points_x[POINT_COUNT];
  int32_t points_y[POINT_COUNT];
  uint32_t seed =
      (uint32_t)argc * 0xc2b2ae35u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < POINT_COUNT; ++i) {
    seed = seed * 1664525u + 1013904223u;
    points_x[i] = (int32_t)(seed & 0x7fu);
    seed = seed * 1664525u + 1013904223u;
    points_y[i] = (int32_t)(seed & 0x7fu);
    points[i].x = points_x[i];
    points[i].y = points_y[i];
  }

  GridSpec spec = {16, COLUMN_COUNT, ROW_COUNT, 0, 0};
  PointsStructOfArrays struct_of_arrays = {points_x, points_y, POINT_COUNT};
  uint32_t array_of_structs_counts[CELL_COUNT] = {0u};
  uint32_t struct_of_arrays_counts[CELL_COUNT] = {0u};
  uint32_t offsets[CELL_COUNT + 1];
  uint32_t cursor[CELL_COUNT];
  uint32_t indices[POINT_COUNT];
  int32_t head_indices[CELL_COUNT];
  int32_t next_indices[POINT_COUNT];

  grid_count_array_of_structs(points, POINT_COUNT, &spec,
                              array_of_structs_counts);
  grid_count_struct_of_arrays(&struct_of_arrays, &spec,
                              struct_of_arrays_counts);

  uint32_t total =
      grid_prefix_sum_exclusive(array_of_structs_counts, offsets, CELL_COUNT);

  grid_scatter_csr(points, POINT_COUNT, &spec, offsets, cursor, indices);
  grid_build_linked(points, POINT_COUNT, &spec, head_indices, next_indices);

  int32_t query_x = points[argc % POINT_COUNT].x;
  int32_t query_y = points[argc % POINT_COUNT].y;
  int64_t radius_squared = 256;
  uint32_t accumulator =
      total + struct_of_arrays_counts[bin_index_row_major(2, 3, COLUMN_COUNT)];

  accumulator += (uint32_t)bin_index_col_major(2, 3, ROW_COUNT);
  accumulator += (uint32_t)bin_hash_spatial(query_x, query_y, 0x3fu);
  accumulator += (uint32_t)cell_coordinate_wrapped(
      -query_x, spec.origin_x, spec.cell_size, COLUMN_COUNT);
  accumulator += grid_query_stencil_csr(points, offsets, indices, &spec,
                                        query_x, query_y, radius_squared);
  accumulator +=
      grid_query_stencil_linked(points, head_indices, next_indices, &spec,
                                query_x, query_y, radius_squared);
  accumulator +=
      grid_query_linear(points, POINT_COUNT, query_x, query_y, radius_squared);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
