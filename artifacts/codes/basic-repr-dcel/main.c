// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define DCEL_MAX_VERTICES 16u
#define DCEL_MAX_HALF_EDGES 32u
#define DCEL_MAX_FACES 16u
#define DCEL_NIL UINT32_MAX

struct dcel_mesh {
  uint32_t origin_vertex[DCEL_MAX_HALF_EDGES];
  uint32_t twin[DCEL_MAX_HALF_EDGES];
  uint32_t next_half[DCEL_MAX_HALF_EDGES];
  uint32_t previous_half[DCEL_MAX_HALF_EDGES];
  uint32_t face[DCEL_MAX_HALF_EDGES];
  uint32_t vertex_edge[DCEL_MAX_VERTICES];
  uint32_t face_edge[DCEL_MAX_FACES];
  int32_t vertex_x[DCEL_MAX_VERTICES];
  int32_t vertex_y[DCEL_MAX_VERTICES];
  uint32_t vertex_count;
  uint32_t half_edge_count;
  uint32_t face_count;
};

/*
 * Adds a pair of twin half-edges between two vertices, one for each side of the
 * edge. Returns the index of the first half-edge, or DCEL_NIL if there is no
 * room.
 */
static uint32_t dcel_add_edge_pair(struct dcel_mesh *mesh,
                                   uint32_t origin_vertex,
                                   uint32_t destination_vertex,
                                   uint32_t left_face, uint32_t right_face) {
  if (mesh->half_edge_count + 2u > DCEL_MAX_HALF_EDGES) {
    return DCEL_NIL;
  }

  uint32_t first_half = mesh->half_edge_count++;
  uint32_t second_half = mesh->half_edge_count++;

  mesh->origin_vertex[first_half] = origin_vertex;
  mesh->origin_vertex[second_half] = destination_vertex;
  mesh->twin[first_half] = second_half;
  mesh->twin[second_half] = first_half;
  mesh->face[first_half] = left_face;
  mesh->face[second_half] = right_face;
  mesh->next_half[first_half] = DCEL_NIL;
  mesh->previous_half[first_half] = DCEL_NIL;
  mesh->next_half[second_half] = DCEL_NIL;
  mesh->previous_half[second_half] = DCEL_NIL;

  if (mesh->vertex_edge[origin_vertex] == DCEL_NIL) {
    mesh->vertex_edge[origin_vertex] = first_half;
  }

  if (mesh->vertex_edge[destination_vertex] == DCEL_NIL) {
    mesh->vertex_edge[destination_vertex] = second_half;
  }

  return first_half;
}

/*
 * Links the given half-edges into a cycle and records the first one as the edge
 * of its face. Returns the number of half-edges linked.
 */
static uint32_t dcel_link_cycle(struct dcel_mesh *mesh, const uint32_t *halves,
                                uint32_t half_count) {
  for (uint32_t i = 0u; i < half_count; ++i) {
    uint32_t current_half = halves[i];
    uint32_t next_half = halves[(i + 1u) % half_count];

    mesh->next_half[current_half] = next_half;
    mesh->previous_half[next_half] = current_half;
  }

  if (half_count > 0u && mesh->face[halves[0]] < DCEL_MAX_FACES) {
    mesh->face_edge[mesh->face[halves[0]]] = halves[0];
  }

  return half_count;
}

/*
 * Counts the half-edges on a face by following next_half from its edge.
 * Returns the number of half-edges, or 0 if the face has no edge.
 */
static uint32_t dcel_face_edge_count(const struct dcel_mesh *mesh,
                                     uint32_t face_index) {
  uint32_t start_half = mesh->face_edge[face_index];

  if (start_half == DCEL_NIL) {
    return 0u;
  }

  uint32_t current_half = start_half;
  uint32_t edge_count = 0u;

  do {
    current_half = mesh->next_half[current_half];
    ++edge_count;
  } while (current_half != start_half && edge_count <= mesh->half_edge_count);

  return edge_count;
}

/*
 * Counts the half-edges on a face by following previous_half from its edge.
 * Returns the number of half-edges, or 0 if the face has no edge.
 */
static uint32_t dcel_face_reverse_edge_count(const struct dcel_mesh *mesh,
                                             uint32_t face_index) {
  uint32_t start_half = mesh->face_edge[face_index];

  if (start_half == DCEL_NIL) {
    return 0u;
  }

  uint32_t current_half = start_half;
  uint32_t edge_count = 0u;

  do {
    current_half = mesh->previous_half[current_half];
    ++edge_count;
  } while (current_half != start_half && edge_count <= mesh->half_edge_count);

  return edge_count;
}

/*
 * Counts the edges around a vertex by walking its outgoing half-edges.
 * Returns the degree of the vertex, or 0 if it has no edge.
 */
static uint32_t dcel_vertex_degree(const struct dcel_mesh *mesh,
                                   uint32_t vertex_index) {
  uint32_t start_half = mesh->vertex_edge[vertex_index];

  if (start_half == DCEL_NIL) {
    return 0u;
  }

  uint32_t current_half = start_half;
  uint32_t degree = 0u;

  do {
    current_half = mesh->next_half[mesh->twin[current_half]];
    ++degree;
  } while (current_half != start_half && degree <= mesh->half_edge_count);

  return degree;
}

/*
 * Returns the vertex at the far end of a half-edge.
 * Returns the destination vertex index.
 */
static uint32_t dcel_destination_vertex(const struct dcel_mesh *mesh,
                                        uint32_t half_index) {
  return mesh->origin_vertex[mesh->twin[half_index]];
}

/*
 * Computes twice the signed area of a face with the shoelace formula, then
 * takes its magnitude. Returns the magnitude of twice the area, or 0 if the
 * face has no edge.
 */
static uint64_t dcel_face_signed_double_area(const struct dcel_mesh *mesh,
                                             uint32_t face_index) {
  uint32_t start_half = mesh->face_edge[face_index];

  if (start_half == DCEL_NIL) {
    return 0u;
  }

  int64_t signed_double_area = 0;
  uint32_t current_half = start_half;
  uint32_t step_count = 0u;

  do {
    uint32_t origin = mesh->origin_vertex[current_half];
    uint32_t destination = mesh->origin_vertex[mesh->twin[current_half]];

    signed_double_area +=
        (int64_t)mesh->vertex_x[origin] * (int64_t)mesh->vertex_y[destination] -
        (int64_t)mesh->vertex_x[destination] * (int64_t)mesh->vertex_y[origin];
    current_half = mesh->next_half[current_half];
    ++step_count;
  } while (current_half != start_half && step_count <= mesh->half_edge_count);

  return signed_double_area < 0 ? (uint64_t)(-signed_double_area)
                                : (uint64_t)signed_double_area;
}

/*
 * Finds the half-edge that leaves from_vertex and arrives at to_vertex.
 * Returns the half-edge index, or DCEL_NIL if there is none.
 */
static uint32_t dcel_find_edge_between(const struct dcel_mesh *mesh,
                                       uint32_t from_vertex,
                                       uint32_t to_vertex) {
  uint32_t start_half = mesh->vertex_edge[from_vertex];

  if (start_half == DCEL_NIL) {
    return DCEL_NIL;
  }

  uint32_t current_half = start_half;
  uint32_t step_count = 0u;

  do {
    if (mesh->origin_vertex[mesh->twin[current_half]] == to_vertex) {
      return current_half;
    }

    current_half = mesh->next_half[mesh->twin[current_half]];
    ++step_count;
  } while (current_half != start_half && step_count <= mesh->half_edge_count);

  return DCEL_NIL;
}

/*
 * Checks that every twin and next link is consistent with the reverse link.
 * Returns 1 if the mesh is consistent, otherwise 0.
 */
static uint32_t dcel_is_valid_twins(const struct dcel_mesh *mesh) {
  for (uint32_t half = 0u; half < mesh->half_edge_count; ++half) {
    uint32_t twin_half = mesh->twin[half];

    if (twin_half >= mesh->half_edge_count || mesh->twin[twin_half] != half) {
      return 0u;
    }

    uint32_t next_half = mesh->next_half[half];

    if (next_half >= mesh->half_edge_count ||
        mesh->previous_half[next_half] != half) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Counts the edges of the first face whose twin lies on the second face.
 * Returns the number of shared edges.
 */
static uint32_t dcel_shared_face_count(const struct dcel_mesh *mesh,
                                       uint32_t first_face,
                                       uint32_t second_face) {
  uint32_t start_half = mesh->face_edge[first_face];

  if (start_half == DCEL_NIL) {
    return 0u;
  }

  uint32_t current_half = start_half;
  uint32_t shared_count = 0u;
  uint32_t step_count = 0u;

  do {
    if (mesh->face[mesh->twin[current_half]] == second_face) {
      ++shared_count;
    }

    current_half = mesh->next_half[current_half];
    ++step_count;
  } while (current_half != start_half && step_count <= mesh->half_edge_count);

  return shared_count;
}

/*
 * Computes the Euler characteristic V - E + F, using the absolute value.
 * Returns the absolute value of the characteristic.
 */
static uint32_t dcel_euler_characteristic(const struct dcel_mesh *mesh) {
  uint32_t edge_count = mesh->half_edge_count / 2u;
  int32_t characteristic = (int32_t)mesh->vertex_count - (int32_t)edge_count +
                           (int32_t)mesh->face_count;

  return (uint32_t)(characteristic < 0 ? -characteristic : characteristic);
}

/*
 * Splits the face of the first half-edge by adding a diagonal between the
 * origins of the two half-edges. Returns the index of the new face, or DCEL_NIL
 * if there is no room.
 */
static uint32_t dcel_split_face_triangle(struct dcel_mesh *mesh,
                                         uint32_t first_half,
                                         uint32_t second_half) {
  if (mesh->face_count >= DCEL_MAX_FACES ||
      mesh->half_edge_count + 2u > DCEL_MAX_HALF_EDGES) {
    return DCEL_NIL;
  }

  uint32_t old_face = mesh->face[first_half];
  uint32_t new_face = mesh->face_count++;
  uint32_t previous_first = mesh->previous_half[first_half];
  uint32_t previous_second = mesh->previous_half[second_half];
  uint32_t first_new_half =
      dcel_add_edge_pair(mesh, mesh->origin_vertex[first_half],
                         mesh->origin_vertex[second_half], old_face, new_face);
  uint32_t second_new_half = first_new_half + 1u;

  mesh->next_half[previous_first] = first_new_half;
  mesh->previous_half[first_new_half] = previous_first;
  mesh->next_half[first_new_half] = second_half;
  mesh->previous_half[second_half] = first_new_half;

  mesh->next_half[previous_second] = second_new_half;
  mesh->previous_half[second_new_half] = previous_second;
  mesh->next_half[second_new_half] = first_half;
  mesh->previous_half[first_half] = second_new_half;

  for (uint32_t current_half = first_half; current_half != second_new_half;
       current_half = mesh->next_half[current_half]) {
    mesh->face[current_half] = new_face;
  }

  mesh->face[second_new_half] = new_face;
  mesh->face_edge[old_face] = first_new_half;
  mesh->face_edge[new_face] = second_new_half;

  return new_face;
}

/*
 * Builds a square subdivided into two faces, runs every mesh query, and folds
 * the results into an exit code. Returns the checksum masked to 7 bits, plus 1
 * if the first argument byte is zero.
 */
int main(int argc, char **argv) {
  int32_t scale =
      (int32_t)((unsigned)(argc + (unsigned char)argv[0][0]) & 0x7u) + 1;
  struct dcel_mesh mesh;

  mesh.vertex_count = 4u;
  mesh.half_edge_count = 0u;
  mesh.face_count = 2u;

  for (uint32_t i = 0u; i < DCEL_MAX_VERTICES; ++i) {
    mesh.vertex_edge[i] = DCEL_NIL;
    mesh.vertex_x[i] = 0;
    mesh.vertex_y[i] = 0;
  }

  for (uint32_t i = 0u; i < DCEL_MAX_FACES; ++i) {
    mesh.face_edge[i] = DCEL_NIL;
  }

  mesh.vertex_x[0] = 0;
  mesh.vertex_y[0] = 0;
  mesh.vertex_x[1] = 2 * scale;
  mesh.vertex_y[1] = 0;
  mesh.vertex_x[2] = 3 * scale;
  mesh.vertex_y[2] = 2 * scale;
  mesh.vertex_x[3] = 0;
  mesh.vertex_y[3] = 2 * scale;

  // Inner quad face 0 (CCW), outer face 1 (CW).
  uint32_t edge_01 = dcel_add_edge_pair(&mesh, 0u, 1u, 0u, 1u);
  uint32_t edge_12 = dcel_add_edge_pair(&mesh, 1u, 2u, 0u, 1u);
  uint32_t edge_23 = dcel_add_edge_pair(&mesh, 2u, 3u, 0u, 1u);
  uint32_t edge_30 = dcel_add_edge_pair(&mesh, 3u, 0u, 0u, 1u);

  uint32_t inner_halves[4] = {edge_01, edge_12, edge_23, edge_30};
  uint32_t outer_halves[4] = {edge_30 + 1u, edge_23 + 1u, edge_12 + 1u,
                              edge_01 + 1u};
  uint64_t checksum = 0u;

  checksum += dcel_link_cycle(&mesh, inner_halves, 4u);
  checksum += dcel_link_cycle(&mesh, outer_halves, 4u);
  checksum += dcel_is_valid_twins(&mesh);
  checksum += dcel_face_edge_count(&mesh, 0u);
  checksum += dcel_face_reverse_edge_count(&mesh, 1u);
  checksum += dcel_vertex_degree(&mesh, 0u);
  checksum += dcel_destination_vertex(&mesh, edge_01);
  checksum += dcel_face_signed_double_area(&mesh, 0u);
  checksum += dcel_find_edge_between(&mesh, 1u, 2u);
  checksum += dcel_shared_face_count(&mesh, 0u, 1u);
  checksum += dcel_euler_characteristic(&mesh);

  uint32_t new_face = dcel_split_face_triangle(&mesh, edge_01, edge_23);

  checksum += new_face;
  checksum += dcel_is_valid_twins(&mesh);
  checksum += dcel_face_edge_count(&mesh, new_face);
  checksum += dcel_shared_face_count(&mesh, 0u, new_face);
  checksum += dcel_euler_characteristic(&mesh);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
