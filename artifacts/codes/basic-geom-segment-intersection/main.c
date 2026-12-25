// @esw loop signed array float char struct
#include <stddef.h>
#include <stdint.h>

#define SEGMENT_COUNT 16
#define COORDINATE_MASK 0x7f
#define COORDINATE_BIAS 64
#define SEED_MASK 0xf
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

typedef struct {
  Point2i a;
  Point2i b;
} Segment2i;

/*
 * Returns the turn direction of the path a to b to c.
 * Returns 1 for a counter-clockwise turn, -1 for a clockwise turn, and 0 for
 * collinear points.
 */
int orientation_sign(Point2i a, Point2i b, Point2i c) {
  int64_t cross_product = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                          (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);

  return (cross_product > 0) - (cross_product < 0);
}

/*
 * Checks whether point p lies on the closed segment from a to b.
 * Returns 1 if p is on the segment, otherwise 0.
 */
int point_on_segment(Point2i a, Point2i b, Point2i p) {
  if (orientation_sign(a, b, p) != 0) {
    return 0;
  }

  int32_t min_x = a.x < b.x ? a.x : b.x;
  int32_t max_x = a.x > b.x ? a.x : b.x;
  int32_t min_y = a.y < b.y ? a.y : b.y;
  int32_t max_y = a.y > b.y ? a.y : b.y;

  return p.x >= min_x && p.x <= max_x && p.y >= min_y && p.y <= max_y;
}

/*
 * Checks whether two segments cross at interior points, excluding endpoint
 * touches. Returns 1 if they properly cross, otherwise 0.
 */
int segments_intersect_proper(Segment2i first_segment,
                              Segment2i second_segment) {
  int second_start_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.a);
  int second_end_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.b);
  int first_start_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.a);
  int first_end_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.b);

  return (second_start_side * second_end_side < 0) &&
         (first_start_side * first_end_side < 0);
}

/*
 * Checks whether two segments intersect, including proper crossings and
 * endpoint touches. Returns 1 if they intersect, otherwise 0.
 */
int segments_intersect_full(Segment2i first_segment, Segment2i second_segment) {
  int second_start_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.a);
  int second_end_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.b);
  int first_start_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.a);
  int first_end_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.b);

  if (second_start_side != second_end_side &&
      first_start_side != first_end_side) {
    return 1;
  }

  if (second_start_side == 0 &&
      point_on_segment(first_segment.a, first_segment.b, second_segment.a)) {
    return 1;
  }

  if (second_end_side == 0 &&
      point_on_segment(first_segment.a, first_segment.b, second_segment.b)) {
    return 1;
  }

  if (first_start_side == 0 &&
      point_on_segment(second_segment.a, second_segment.b, first_segment.a)) {
    return 1;
  }

  if (first_end_side == 0 &&
      point_on_segment(second_segment.a, second_segment.b, first_segment.b)) {
    return 1;
  }

  return 0;
}

/*
 * Checks segment intersection, rejecting pairs with disjoint bounding boxes
 * before the full test. Returns 1 if the segments intersect, otherwise 0.
 */
int segments_intersect_bounding_box_first(Segment2i first_segment,
                                          Segment2i second_segment) {
  int32_t first_min_x = first_segment.a.x < first_segment.b.x
                            ? first_segment.a.x
                            : first_segment.b.x;
  int32_t first_max_x = first_segment.a.x > first_segment.b.x
                            ? first_segment.a.x
                            : first_segment.b.x;
  int32_t second_min_x = second_segment.a.x < second_segment.b.x
                             ? second_segment.a.x
                             : second_segment.b.x;
  int32_t second_max_x = second_segment.a.x > second_segment.b.x
                             ? second_segment.a.x
                             : second_segment.b.x;

  if (first_max_x < second_min_x || second_max_x < first_min_x) {
    return 0;
  }

  int32_t first_min_y = first_segment.a.y < first_segment.b.y
                            ? first_segment.a.y
                            : first_segment.b.y;
  int32_t first_max_y = first_segment.a.y > first_segment.b.y
                            ? first_segment.a.y
                            : first_segment.b.y;
  int32_t second_min_y = second_segment.a.y < second_segment.b.y
                             ? second_segment.a.y
                             : second_segment.b.y;
  int32_t second_max_y = second_segment.a.y > second_segment.b.y
                             ? second_segment.a.y
                             : second_segment.b.y;

  if (first_max_y < second_min_y || second_max_y < first_min_y) {
    return 0;
  }

  return segments_intersect_full(first_segment, second_segment);
}

/*
 * Checks segment intersection by computing every test without early returns.
 * Returns 1 if the segments intersect, otherwise 0.
 */
int segments_intersect_branchless(Segment2i first_segment,
                                  Segment2i second_segment) {
  int second_start_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.a);
  int second_end_side =
      orientation_sign(first_segment.a, first_segment.b, second_segment.b);
  int first_start_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.a);
  int first_end_side =
      orientation_sign(second_segment.a, second_segment.b, first_segment.b);
  int is_proper_crossing = ((second_start_side * second_end_side) < 0) &
                           ((first_start_side * first_end_side) < 0);
  int second_start_on_first =
      (int)(second_start_side == 0 &&
            point_on_segment(first_segment.a, first_segment.b,
                             second_segment.a));
  int second_end_on_first =
      (int)(second_end_side == 0 &&
            point_on_segment(first_segment.a, first_segment.b,
                             second_segment.b));
  int first_start_on_second =
      (int)(first_start_side == 0 &&
            point_on_segment(second_segment.a, second_segment.b,
                             first_segment.a));
  int first_end_on_second =
      (int)(first_end_side == 0 &&
            point_on_segment(second_segment.a, second_segment.b,
                             first_segment.b));

  return is_proper_crossing | second_start_on_first | second_end_on_first |
         first_start_on_second | first_end_on_second;
}

/*
 * Checks whether two collinear segments share any part of their extent.
 * Returns 1 if they overlap on a common line, otherwise 0.
 */
int segments_parallel_overlap(Segment2i first_segment,
                              Segment2i second_segment) {
  if (orientation_sign(first_segment.a, first_segment.b, second_segment.a) !=
          0 ||
      orientation_sign(first_segment.a, first_segment.b, second_segment.b) !=
          0) {
    return 0;
  }

  int32_t first_min_x = first_segment.a.x < first_segment.b.x
                            ? first_segment.a.x
                            : first_segment.b.x;
  int32_t first_max_x = first_segment.a.x > first_segment.b.x
                            ? first_segment.a.x
                            : first_segment.b.x;
  int32_t second_min_x = second_segment.a.x < second_segment.b.x
                             ? second_segment.a.x
                             : second_segment.b.x;
  int32_t second_max_x = second_segment.a.x > second_segment.b.x
                             ? second_segment.a.x
                             : second_segment.b.x;
  int32_t first_min_y = first_segment.a.y < first_segment.b.y
                            ? first_segment.a.y
                            : first_segment.b.y;
  int32_t first_max_y = first_segment.a.y > first_segment.b.y
                            ? first_segment.a.y
                            : first_segment.b.y;
  int32_t second_min_y = second_segment.a.y < second_segment.b.y
                             ? second_segment.a.y
                             : second_segment.b.y;
  int32_t second_max_y = second_segment.a.y > second_segment.b.y
                             ? second_segment.a.y
                             : second_segment.b.y;

  return (first_min_x <= second_max_x && second_min_x <= first_max_x) &&
         (first_min_y <= second_max_y && second_min_y <= first_max_y);
}

/*
 * Checks whether a horizontal segment and a vertical segment intersect.
 * Returns 1 if they intersect, or 0 if either segment is not axis aligned as
 * expected.
 */
int segments_intersect_axis_aligned(Segment2i horizontal_segment,
                                    Segment2i vertical_segment) {
  if (horizontal_segment.a.y != horizontal_segment.b.y ||
      vertical_segment.a.x != vertical_segment.b.x) {
    return 0;
  }

  int32_t horizontal_min_x = horizontal_segment.a.x < horizontal_segment.b.x
                                 ? horizontal_segment.a.x
                                 : horizontal_segment.b.x;
  int32_t horizontal_max_x = horizontal_segment.a.x > horizontal_segment.b.x
                                 ? horizontal_segment.a.x
                                 : horizontal_segment.b.x;
  int32_t vertical_min_y = vertical_segment.a.y < vertical_segment.b.y
                               ? vertical_segment.a.y
                               : vertical_segment.b.y;
  int32_t vertical_max_y = vertical_segment.a.y > vertical_segment.b.y
                               ? vertical_segment.a.y
                               : vertical_segment.b.y;

  return vertical_segment.a.x >= horizontal_min_x &&
         vertical_segment.a.x <= horizontal_max_x &&
         horizontal_segment.a.y >= vertical_min_y &&
         horizontal_segment.a.y <= vertical_max_y;
}

/*
 * Counts proper crossings among all segment pairs, reading endpoints from
 * separate coordinate arrays. Returns the number of intersecting pairs.
 */
size_t segments_intersect_structure_of_arrays(const int32_t *start_x,
                                              const int32_t *start_y,
                                              const int32_t *end_x,
                                              const int32_t *end_y,
                                              size_t segment_count) {
  size_t hit_count = 0;

  for (size_t i = 0; i < segment_count; ++i) {
    Segment2i first_segment = {{start_x[i], start_y[i]}, {end_x[i], end_y[i]}};

    for (size_t j = i + 1; j < segment_count; ++j) {
      Segment2i second_segment = {{start_x[j], start_y[j]},
                                  {end_x[j], end_y[j]}};

      hit_count +=
          (size_t)segments_intersect_proper(first_segment, second_segment);
    }
  }

  return hit_count;
}

/*
 * Finds whether any pair of segments intersects, stopping at the first hit.
 * Returns 1 if an intersecting pair exists, otherwise 0.
 */
int segments_intersect_any_with_early_exit(const Segment2i *segments,
                                           size_t segment_count) {
  for (size_t i = 0; i < segment_count; ++i) {
    for (size_t j = i + 1; j < segment_count; ++j) {
      if (segments_intersect_bounding_box_first(segments[i], segments[j])) {
        return 1;
      }
    }
  }

  return 0;
}

/*
 * Counts every intersecting segment pair using the full intersection test.
 * Returns the number of intersecting pairs.
 */
size_t segments_intersect_count_pairs(const Segment2i *segments,
                                      size_t segment_count) {
  size_t hit_count = 0;

  for (size_t i = 0; i < segment_count; ++i) {
    for (size_t j = i + 1; j < segment_count; ++j) {
      hit_count += (size_t)segments_intersect_full(segments[i], segments[j]);
    }
  }

  return hit_count;
}

/*
 * Counts intersecting segment pairs using the bounding box pre-check.
 * Returns the number of intersecting pairs.
 */
size_t segments_intersect_count_with_pruning(const Segment2i *segments,
                                             size_t segment_count) {
  size_t hit_count = 0;

  for (size_t i = 0; i < segment_count; ++i) {
    for (size_t j = i + 1; j < segment_count; ++j) {
      hit_count += (size_t)segments_intersect_bounding_box_first(segments[i],
                                                                 segments[j]);
    }
  }

  return hit_count;
}

/*
 * Computes the squared distance from a point to the nearest point on a segment.
 * Returns the squared distance, approximated in double precision.
 */
double segments_point_squared_distance(Point2i point, Segment2i segment) {
  double segment_x = (double)segment.b.x - (double)segment.a.x;
  double segment_y = (double)segment.b.y - (double)segment.a.y;
  double offset_x = (double)point.x - (double)segment.a.x;
  double offset_y = (double)point.y - (double)segment.a.y;
  double length_squared = segment_x * segment_x + segment_y * segment_y;
  double projection = segment_x * offset_x + segment_y * offset_y;

  if (length_squared == 0.0 || projection <= 0.0) {
    return offset_x * offset_x + offset_y * offset_y;
  }

  if (projection >= length_squared) {
    double end_offset_x = (double)point.x - (double)segment.b.x;
    double end_offset_y = (double)point.y - (double)segment.b.y;

    return end_offset_x * end_offset_x + end_offset_y * end_offset_y;
  }

  double cross = segment_x * offset_y - segment_y * offset_x;

  return cross * cross / length_squared;
}

/*
 * Generates segments from the arguments, runs every intersection function, and
 * folds the results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  Segment2i segments[SEGMENT_COUNT];
  int32_t start_x[SEGMENT_COUNT];
  int32_t start_y[SEGMENT_COUNT];
  int32_t end_x[SEGMENT_COUNT];
  int32_t end_y[SEGMENT_COUNT];
  int32_t seed = (int32_t)argc * 11 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SEGMENT_COUNT; ++i) {
    start_x[i] = ((seed + (int32_t)i * 37) & COORDINATE_MASK) - COORDINATE_BIAS;
    start_y[i] =
        ((seed * 3 + (int32_t)i * 23) & COORDINATE_MASK) - COORDINATE_BIAS;
    end_x[i] =
        ((seed * 5 + (int32_t)i * 41) & COORDINATE_MASK) - COORDINATE_BIAS;
    end_y[i] =
        ((seed * 7 + (int32_t)i * 17) & COORDINATE_MASK) - COORDINATE_BIAS;
    segments[i].a.x = start_x[i];
    segments[i].a.y = start_y[i];
    segments[i].b.x = end_x[i];
    segments[i].b.y = end_y[i];
  }

  Segment2i horizontal_segment = {{-20, 0}, {20, 0}};
  Segment2i vertical_segment = {{seed & SEED_MASK, -20},
                                {seed & SEED_MASK, 20}};
  Segment2i collinear_first = {{0, 0}, {30, 30}};
  Segment2i collinear_second = {{10, 10}, {40, 40}};

  uint32_t accumulator = 0;
  accumulator +=
      (uint32_t)(orientation_sign(segments[0].a, segments[0].b, segments[1].a) +
                 2);
  accumulator += (uint32_t)point_on_segment(
      horizontal_segment.a, horizontal_segment.b, vertical_segment.a);
  accumulator += (uint32_t)segments_intersect_proper(segments[0], segments[1]);
  accumulator += (uint32_t)segments_intersect_full(segments[1], segments[2]);
  accumulator +=
      (uint32_t)segments_intersect_bounding_box_first(segments[2], segments[3]);
  accumulator +=
      (uint32_t)segments_intersect_branchless(segments[0], segments[2]);
  accumulator +=
      (uint32_t)segments_parallel_overlap(collinear_first, collinear_second);
  accumulator += (uint32_t)segments_intersect_axis_aligned(horizontal_segment,
                                                           vertical_segment);
  accumulator += (uint32_t)segments_intersect_structure_of_arrays(
      start_x, start_y, end_x, end_y, SEGMENT_COUNT);
  accumulator +=
      (uint32_t)segments_intersect_any_with_early_exit(segments, SEGMENT_COUNT);
  accumulator +=
      (uint32_t)segments_intersect_count_pairs(segments, SEGMENT_COUNT);
  accumulator +=
      (uint32_t)segments_intersect_count_with_pruning(segments, SEGMENT_COUNT);

  double node_to_wall_squared_distance =
      segments_point_squared_distance(segments[0].a, segments[1]);

  return (int)((accumulator ^ (uint32_t)node_to_wall_squared_distance) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
