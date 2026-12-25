// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VERLET_FIXED_POINT_SCALE 1024
#define PARTICLE_COUNT 16u
#define INTEGRATION_STEP_COUNT 24u

typedef struct {
  int64_t position;
  int64_t velocity;
  int64_t acceleration;
} ParticleRecord;

/*
 * Returns the spring acceleration -spring_constant * position in fixed point.
 */
int64_t verlet_spring_acceleration(int64_t position, int64_t spring_constant) {
  return -(spring_constant * position) / VERLET_FIXED_POINT_SCALE;
}

/*
 * Returns the gravity and drag acceleration gravity - drag_coefficient *
 * velocity in fixed point.
 */
int64_t verlet_gravity_drag_acceleration(int64_t velocity, int64_t gravity,
                                         int64_t drag_coefficient) {
  return gravity - (drag_coefficient * velocity) / VERLET_FIXED_POINT_SCALE;
}

/*
 * Returns the next position from the current and previous positions and the
 * acceleration.
 */
int64_t verlet_position_step(int64_t position, int64_t previous_position,
                             int64_t acceleration, int64_t squared_time_step) {
  return 2 * position - previous_position +
         (acceleration * squared_time_step) / VERLET_FIXED_POINT_SCALE;
}

/*
 * Integrates the spring with position Verlet steps.
 * Returns the final position.
 */
int64_t verlet_position_loop(int64_t initial_position, int64_t initial_velocity,
                             int64_t spring_constant, int64_t time_step,
                             size_t step_count) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t initial_acceleration =
      verlet_spring_acceleration(initial_position, spring_constant);
  int64_t previous_position =
      initial_position -
      (initial_velocity * time_step) / VERLET_FIXED_POINT_SCALE +
      (initial_acceleration * squared_time_step) /
          (2 * VERLET_FIXED_POINT_SCALE);
  int64_t position = initial_position;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t acceleration =
        verlet_spring_acceleration(position, spring_constant);
    int64_t next_position = verlet_position_step(
        position, previous_position, acceleration, squared_time_step);

    previous_position = position;
    position = next_position;
  }

  return position;
}

/*
 * Advances the position, velocity and acceleration in place by one velocity
 * Verlet step. Returns the new position.
 */
int64_t verlet_velocity_step(int64_t *position, int64_t *velocity,
                             int64_t *acceleration, int64_t spring_constant,
                             int64_t time_step) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t next_position =
      *position + (*velocity * time_step) / VERLET_FIXED_POINT_SCALE +
      (*acceleration * squared_time_step) / (2 * VERLET_FIXED_POINT_SCALE);
  int64_t next_acceleration =
      verlet_spring_acceleration(next_position, spring_constant);
  int64_t next_velocity =
      *velocity + ((*acceleration + next_acceleration) * time_step) /
                      (2 * VERLET_FIXED_POINT_SCALE);

  *position = next_position;
  *velocity = next_velocity;
  *acceleration = next_acceleration;

  return next_position;
}

/*
 * Integrates the spring with velocity Verlet steps.
 * Returns the final position and stores the final velocity in output_velocity.
 */
int64_t verlet_velocity_loop(int64_t initial_position, int64_t initial_velocity,
                             int64_t spring_constant, int64_t time_step,
                             size_t step_count, int64_t *output_velocity) {
  int64_t position = initial_position;
  int64_t velocity = initial_velocity;
  int64_t acceleration = verlet_spring_acceleration(position, spring_constant);

  for (size_t i = 0; i < step_count; ++i) {
    verlet_velocity_step(&position, &velocity, &acceleration, spring_constant,
                         time_step);
  }

  *output_velocity = velocity;
  return position;
}

/*
 * Integrates the spring with leapfrog steps.
 * Returns the final position and stores the synchronized final velocity in
 * output_velocity.
 */
int64_t verlet_leapfrog_loop(int64_t initial_position, int64_t initial_velocity,
                             int64_t spring_constant, int64_t time_step,
                             size_t step_count, int64_t *output_velocity) {
  int64_t position = initial_position;
  int64_t half_velocity =
      initial_velocity +
      (verlet_spring_acceleration(initial_position, spring_constant) *
       time_step) /
          (2 * VERLET_FIXED_POINT_SCALE);

  for (size_t i = 0; i < step_count; ++i) {
    position += (half_velocity * time_step) / VERLET_FIXED_POINT_SCALE;

    int64_t acceleration =
        verlet_spring_acceleration(position, spring_constant);

    half_velocity += (acceleration * time_step) / VERLET_FIXED_POINT_SCALE;
  }

  int64_t final_acceleration =
      verlet_spring_acceleration(position, spring_constant);

  *output_velocity = half_velocity - (final_acceleration * time_step) /
                                         (2 * VERLET_FIXED_POINT_SCALE);
  return position;
}

/*
 * Integrates the spring with Beeman steps.
 * Returns the final position and stores the final velocity in output_velocity.
 */
int64_t verlet_beeman_loop(int64_t initial_position, int64_t initial_velocity,
                           int64_t spring_constant, int64_t time_step,
                           size_t step_count, int64_t *output_velocity) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t position = initial_position;
  int64_t velocity = initial_velocity;
  int64_t current_acceleration =
      verlet_spring_acceleration(position, spring_constant);
  int64_t previous_acceleration = current_acceleration;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t next_position =
        position + (velocity * time_step) / VERLET_FIXED_POINT_SCALE +
        ((4 * current_acceleration - previous_acceleration) *
         squared_time_step) /
            (6 * VERLET_FIXED_POINT_SCALE);
    int64_t next_acceleration =
        verlet_spring_acceleration(next_position, spring_constant);
    int64_t next_velocity =
        velocity + ((2 * next_acceleration + 5 * current_acceleration -
                     previous_acceleration) *
                    time_step) /
                       (6 * VERLET_FIXED_POINT_SCALE);

    position = next_position;
    velocity = next_velocity;
    previous_acceleration = current_acceleration;
    current_acceleration = next_acceleration;
  }

  *output_velocity = velocity;
  return position;
}

/*
 * Advances an array of particles by one velocity Verlet step each.
 * Returns the sum of the new positions.
 */
int64_t verlet_array_of_structs_step(ParticleRecord *particles,
                                     size_t particle_count,
                                     int64_t spring_constant,
                                     int64_t time_step) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t position_sum = 0;

  for (size_t i = 0; i < particle_count; ++i) {
    ParticleRecord *particle = &particles[i];
    int64_t next_position =
        particle->position +
        (particle->velocity * time_step) / VERLET_FIXED_POINT_SCALE +
        (particle->acceleration * squared_time_step) /
            (2 * VERLET_FIXED_POINT_SCALE);
    int64_t next_acceleration =
        verlet_spring_acceleration(next_position, spring_constant);

    particle->velocity +=
        ((particle->acceleration + next_acceleration) * time_step) /
        (2 * VERLET_FIXED_POINT_SCALE);
    particle->position = next_position;
    particle->acceleration = next_acceleration;
    position_sum += next_position;
  }

  return position_sum;
}

/*
 * Advances parallel position, velocity and acceleration arrays by one velocity
 * Verlet step each. Returns the sum of the new positions.
 */
int64_t verlet_structure_of_arrays_step(int64_t *positions, int64_t *velocities,
                                        int64_t *accelerations,
                                        size_t particle_count,
                                        int64_t spring_constant,
                                        int64_t time_step) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t position_sum = 0;

  for (size_t i = 0; i < particle_count; ++i) {
    int64_t next_position =
        positions[i] + (velocities[i] * time_step) / VERLET_FIXED_POINT_SCALE +
        (accelerations[i] * squared_time_step) / (2 * VERLET_FIXED_POINT_SCALE);
    int64_t next_acceleration =
        verlet_spring_acceleration(next_position, spring_constant);

    velocities[i] += ((accelerations[i] + next_acceleration) * time_step) /
                     (2 * VERLET_FIXED_POINT_SCALE);
    positions[i] = next_position;
    accelerations[i] = next_acceleration;
    position_sum += next_position;
  }

  return position_sum;
}

/*
 * Integrates a spring inside a box with position Verlet steps, clamping
 * positions at the box edges. Returns the final position.
 */
int64_t verlet_clamp_box(int64_t initial_position,
                         int64_t initial_previous_position, int64_t gravity,
                         int64_t drag_coefficient, int64_t time_step,
                         int64_t lower_bound, int64_t upper_bound,
                         size_t step_count) {
  int64_t squared_time_step =
      (time_step * time_step) / VERLET_FIXED_POINT_SCALE;
  int64_t position = initial_position;
  int64_t previous_position = initial_previous_position;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t velocity =
        ((position - previous_position) * VERLET_FIXED_POINT_SCALE) / time_step;
    int64_t acceleration =
        verlet_gravity_drag_acceleration(velocity, gravity, drag_coefficient);
    int64_t next_position = verlet_position_step(
        position, previous_position, acceleration, squared_time_step);

    previous_position = position;

    if (next_position < lower_bound) {
      int64_t overshoot = lower_bound - next_position;

      next_position = lower_bound + overshoot / 2;
      previous_position = lower_bound;
    } else if (next_position > upper_bound) {
      int64_t overshoot = next_position - upper_bound;

      next_position = upper_bound - overshoot / 2;
      previous_position = upper_bound;
    }

    position = next_position;
  }

  return position;
}

/*
 * Returns the mechanical energy, the kinetic term plus the spring potential
 * term, in fixed point.
 */
int64_t verlet_mechanical_energy(int64_t position, int64_t velocity,
                                 int64_t spring_constant) {
  return (velocity * velocity) / (2 * VERLET_FIXED_POINT_SCALE) +
         (spring_constant *
          ((position * position) / VERLET_FIXED_POINT_SCALE)) /
             (2 * VERLET_FIXED_POINT_SCALE);
}

/*
 * Runs every Verlet variant with inputs derived from argc and returns an exit
 * code from the results.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0xf);
  int64_t initial_position = 1024 + base_value * 16;
  int64_t initial_velocity = 64 * (base_value - 7);
  int64_t spring_constant = 1024 + base_value * 32;
  int64_t time_step = 64;
  ParticleRecord particles[PARTICLE_COUNT];
  int64_t positions[PARTICLE_COUNT];
  int64_t velocities[PARTICLE_COUNT];
  int64_t accelerations[PARTICLE_COUNT];

  for (size_t i = 0; i < PARTICLE_COUNT; ++i) {
    int64_t particle_position = initial_position + (int64_t)i * 32;
    int64_t particle_velocity = initial_velocity - (int64_t)i * 8;
    int64_t particle_acceleration =
        verlet_spring_acceleration(particle_position, spring_constant);

    particles[i] = (ParticleRecord){particle_position, particle_velocity,
                                    particle_acceleration};
    positions[i] = particle_position;
    velocities[i] = particle_velocity;
    accelerations[i] = particle_acceleration;
  }

  int64_t velocity_verlet_velocity = 0;
  int64_t leapfrog_velocity = 0;
  int64_t beeman_velocity = 0;
  int64_t velocity_verlet_position = verlet_velocity_loop(
      initial_position, initial_velocity, spring_constant, time_step,
      INTEGRATION_STEP_COUNT, &velocity_verlet_velocity);
  int64_t leapfrog_position = verlet_leapfrog_loop(
      initial_position, initial_velocity, spring_constant, time_step,
      INTEGRATION_STEP_COUNT, &leapfrog_velocity);
  int64_t beeman_position =
      verlet_beeman_loop(initial_position, initial_velocity, spring_constant,
                         time_step, INTEGRATION_STEP_COUNT, &beeman_velocity);
  int64_t accumulated_value =
      velocity_verlet_position + velocity_verlet_velocity + leapfrog_position +
      leapfrog_velocity + beeman_position + beeman_velocity;

  accumulated_value +=
      verlet_position_loop(initial_position, initial_velocity, spring_constant,
                           time_step, INTEGRATION_STEP_COUNT);
  accumulated_value += verlet_array_of_structs_step(particles, PARTICLE_COUNT,
                                                    spring_constant, time_step);
  accumulated_value += verlet_structure_of_arrays_step(
      positions, velocities, accelerations, PARTICLE_COUNT, spring_constant,
      time_step);
  accumulated_value += verlet_clamp_box(512, 480, -256, 32, time_step, 0, 2048,
                                        INTEGRATION_STEP_COUNT);
  accumulated_value += verlet_mechanical_energy(
      velocity_verlet_position, velocity_verlet_velocity, spring_constant);
  accumulated_value += verlet_mechanical_energy(
      leapfrog_position, leapfrog_velocity, spring_constant);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
