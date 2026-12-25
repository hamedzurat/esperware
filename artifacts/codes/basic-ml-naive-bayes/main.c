// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define SAMPLE_COUNT 64
#define QUERY_COUNT 16
#define FEATURE_COUNT 4
#define BINARY_CLASS_COUNT 2
#define BINARY_VALUE_COUNT 2
#define MULTICLASS_COUNT 4
#define Q8_SHIFT 8u
#define Q8_SCALE 256
#define PROBABILITY_SCALE 1024u
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define REAL_MASK 0x3fu
#define REAL_OFFSET 32
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

struct BernoulliNaiveBayes {
  uint32_t class_counts[BINARY_CLASS_COUNT];
  uint32_t feature_on_counts[BINARY_CLASS_COUNT][FEATURE_COUNT];
  uint32_t feature_off_counts[BINARY_CLASS_COUNT][FEATURE_COUNT];
};

struct MultinomialNaiveBayes {
  uint32_t class_counts[MULTICLASS_COUNT];
  uint32_t feature_sums[MULTICLASS_COUNT][FEATURE_COUNT];
  uint32_t total_words[MULTICLASS_COUNT];
};

struct GaussianNaiveBayes {
  uint32_t class_counts[BINARY_CLASS_COUNT];
  int32_t means[BINARY_CLASS_COUNT][FEATURE_COUNT];
  int32_t variances[BINARY_CLASS_COUNT][FEATURE_COUNT];
};

/*
 * Returns log2 of a value in Q8 fixed point, using the leading bit plus a
 * linear fraction. Returns 0 when value is 0.
 */
int32_t log2_q8(uint32_t value) {
  if (value == 0) {
    return 0;
  }

  uint32_t most_significant_bit = 0;
  uint32_t remaining_value = value;

  while (remaining_value > 1u) {
    remaining_value >>= 1u;
    ++most_significant_bit;
  }

  uint32_t power_of_two = 1u << most_significant_bit;
  uint32_t fraction =
      ((value - power_of_two) << Q8_SHIFT) >> most_significant_bit;

  return (int32_t)((most_significant_bit << Q8_SHIFT) + fraction);
}

/*
 * Counts each binary feature per class, using an if statement for each feature
 * value. Returns nothing; the model is updated in place.
 */
void fit_bernoulli_branch(struct BernoulliNaiveBayes *model,
                          const uint8_t *features, const uint8_t *labels,
                          size_t sample_count) {
  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x1u;

    ++model->class_counts[class_index];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      if (features[i * FEATURE_COUNT + feature_index]) {
        ++model->feature_on_counts[class_index][feature_index];
      } else {
        ++model->feature_off_counts[class_index][feature_index];
      }
    }
  }
}

/*
 * Counts each binary feature per class, using arithmetic instead of branches.
 * Returns nothing; the model is updated in place.
 */
void fit_bernoulli_branchless(struct BernoulliNaiveBayes *model,
                              const uint8_t *features, const uint8_t *labels,
                              size_t sample_count) {
  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x1u;

    ++model->class_counts[class_index];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      uint32_t is_feature_on =
          (uint32_t)(features[i * FEATURE_COUNT + feature_index] != 0u);

      model->feature_on_counts[class_index][feature_index] += is_feature_on;
      model->feature_off_counts[class_index][feature_index] +=
          1u - is_feature_on;
    }
  }
}

/*
 * Predicts a binary label by comparing Laplace-smoothed class scores as
 * fixed-point products. Returns 1 when class 1 scores higher than class 0,
 * otherwise 0.
 */
uint8_t predict_bernoulli_product(const struct BernoulliNaiveBayes *model,
                                  const uint8_t features[FEATURE_COUNT]) {
  uint64_t score[BINARY_CLASS_COUNT];

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    uint64_t product = (uint64_t)model->class_counts[class_index] + 1u;
    uint32_t denominator =
        model->class_counts[class_index] + BINARY_VALUE_COUNT;

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      uint32_t numerator =
          (features[feature_index]
               ? model->feature_on_counts[class_index][feature_index]
               : model->feature_off_counts[class_index][feature_index]) +
          1u;

      product *= (numerator * PROBABILITY_SCALE) / denominator;
    }

    score[class_index] = product;
  }

  return (uint8_t)(score[1] > score[0]);
}

/*
 * Predicts a binary label by summing log2 terms for each class score.
 * Returns 1 when class 1 scores higher than class 0, otherwise 0.
 */
uint8_t predict_bernoulli_log(const struct BernoulliNaiveBayes *model,
                              const uint8_t features[FEATURE_COUNT]) {
  int32_t score[BINARY_CLASS_COUNT];

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    int32_t accumulator = log2_q8(model->class_counts[class_index] + 1u);
    int32_t log_denominator =
        log2_q8(model->class_counts[class_index] + BINARY_VALUE_COUNT);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      uint32_t numerator =
          (features[feature_index]
               ? model->feature_on_counts[class_index][feature_index]
               : model->feature_off_counts[class_index][feature_index]) +
          1u;

      accumulator += log2_q8(numerator) - log_denominator;
    }

    score[class_index] = accumulator;
  }

  return (uint8_t)(score[1] > score[0]);
}

/*
 * Predicts a binary label from a precomputed log-odds lookup table for each
 * feature value. Returns 1 when the total log odds are positive, otherwise 0.
 */
uint8_t
predict_bernoulli_log_odds_lookup_table(const struct BernoulliNaiveBayes *model,
                                        const uint8_t features[FEATURE_COUNT]) {
  int32_t log_odds_table[FEATURE_COUNT][BINARY_CLASS_COUNT];

  for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
       ++feature_index) {
    log_odds_table[feature_index][0] =
        log2_q8(model->feature_off_counts[1][feature_index] + 1u) -
        log2_q8(model->feature_off_counts[0][feature_index] + 1u);
    log_odds_table[feature_index][1] =
        log2_q8(model->feature_on_counts[1][feature_index] + 1u) -
        log2_q8(model->feature_on_counts[0][feature_index] + 1u);
  }

  int32_t log_odds =
      log2_q8(model->class_counts[1] + 1u) -
      log2_q8(model->class_counts[0] + 1u) +
      FEATURE_COUNT * (log2_q8(model->class_counts[0] + BINARY_VALUE_COUNT) -
                       log2_q8(model->class_counts[1] + BINARY_VALUE_COUNT));

  for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
       ++feature_index) {
    log_odds += log_odds_table[feature_index][features[feature_index] != 0u];
  }

  return (uint8_t)(log_odds > 0);
}

/*
 * Adds each feature count to its class totals for a multinomial model.
 * Returns nothing; the model is updated in place.
 */
void fit_multinomial(struct MultinomialNaiveBayes *model, const uint8_t *counts,
                     const uint8_t *labels, size_t sample_count) {
  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x3u;

    ++model->class_counts[class_index];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      uint32_t feature_count = counts[i * FEATURE_COUNT + feature_index];

      model->feature_sums[class_index][feature_index] += feature_count;
      model->total_words[class_index] += feature_count;
    }
  }
}

/*
 * Returns the index of the largest score, keeping the first index on ties.
 * Returns the winning class index.
 */
uint8_t predict_multiclass_argmax(const int32_t *scores, size_t class_count) {
  int32_t best_score = scores[0];
  uint8_t best_class_index = 0;

  for (size_t class_index = 1; class_index < class_count; ++class_index) {
    int is_better = scores[class_index] > best_score;

    best_score = is_better ? scores[class_index] : best_score;
    best_class_index = is_better ? (uint8_t)class_index : best_class_index;
  }

  return best_class_index;
}

/*
 * Predicts a multiclass label by summing log-likelihoods of each feature count.
 * Returns the index of the class with the highest score.
 */
uint8_t predict_multinomial_log(const struct MultinomialNaiveBayes *model,
                                const uint8_t counts[FEATURE_COUNT]) {
  int32_t scores[MULTICLASS_COUNT];

  for (size_t class_index = 0; class_index < MULTICLASS_COUNT; ++class_index) {
    int32_t accumulator = log2_q8(model->class_counts[class_index] + 1u);
    int32_t log_denominator =
        log2_q8(model->total_words[class_index] + FEATURE_COUNT);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      accumulator +=
          (int32_t)counts[feature_index] *
          (log2_q8(model->feature_sums[class_index][feature_index] + 1u) -
           log_denominator);
    }

    scores[class_index] = accumulator;
  }

  return predict_multiclass_argmax(scores, MULTICLASS_COUNT);
}

/*
 * Fits Gaussian means and variances in two passes: first the means, then the
 * squared deviations. Returns nothing; the model is updated in place.
 */
void fit_gaussian_two_pass(struct GaussianNaiveBayes *model,
                           const int32_t *values, const uint8_t *labels,
                           size_t sample_count) {
  int64_t value_sum[BINARY_CLASS_COUNT][FEATURE_COUNT] = {{0}};
  int64_t squared_sum[BINARY_CLASS_COUNT][FEATURE_COUNT] = {{0}};

  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x1u;

    ++model->class_counts[class_index];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      value_sum[class_index][feature_index] +=
          values[i * FEATURE_COUNT + feature_index];
    }
  }

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    int64_t denominator = (int64_t)(model->class_counts[class_index]
                                        ? model->class_counts[class_index]
                                        : 1u);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      model->means[class_index][feature_index] =
          (int32_t)(value_sum[class_index][feature_index] / denominator);
    }
  }

  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x1u;

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      int64_t difference = (int64_t)values[i * FEATURE_COUNT + feature_index] -
                           (int64_t)model->means[class_index][feature_index];

      squared_sum[class_index][feature_index] += difference * difference;
    }
  }

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    int64_t denominator = (int64_t)(model->class_counts[class_index]
                                        ? model->class_counts[class_index]
                                        : 1u);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      int32_t variance_value =
          (int32_t)(squared_sum[class_index][feature_index] / denominator);

      model->variances[class_index][feature_index] =
          variance_value < 1 ? 1 : variance_value;
    }
  }
}

/*
 * Fits Gaussian means and variances in one pass, using the sum and sum of
 * squares. Returns nothing; the model is updated in place.
 */
void fit_gaussian_one_pass(struct GaussianNaiveBayes *model,
                           const int32_t *values, const uint8_t *labels,
                           size_t sample_count) {
  int64_t value_sum[BINARY_CLASS_COUNT][FEATURE_COUNT] = {{0}};
  int64_t squared_sum[BINARY_CLASS_COUNT][FEATURE_COUNT] = {{0}};

  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t class_index = labels[i] & 0x1u;

    ++model->class_counts[class_index];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      int64_t sample_value = values[i * FEATURE_COUNT + feature_index];

      value_sum[class_index][feature_index] += sample_value;
      squared_sum[class_index][feature_index] += sample_value * sample_value;
    }
  }

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    int64_t denominator = (int64_t)(model->class_counts[class_index]
                                        ? model->class_counts[class_index]
                                        : 1u);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      int64_t mean_value = value_sum[class_index][feature_index] / denominator;
      int64_t variance_value =
          squared_sum[class_index][feature_index] / denominator -
          mean_value * mean_value;

      model->means[class_index][feature_index] = (int32_t)mean_value;
      model->variances[class_index][feature_index] =
          variance_value < 1 ? 1 : (int32_t)variance_value;
    }
  }
}

/*
 * Scores a sample under each Gaussian class model in Q8 log space.
 * Returns 1 when class 1 scores higher than class 0, otherwise 0.
 */
uint8_t predict_gaussian_score(const struct GaussianNaiveBayes *model,
                               const int32_t sample[FEATURE_COUNT]) {
  int32_t scores[BINARY_CLASS_COUNT];

  for (size_t class_index = 0; class_index < BINARY_CLASS_COUNT;
       ++class_index) {
    int32_t accumulator = log2_q8(model->class_counts[class_index] + 1u);

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      int64_t difference = (int64_t)sample[feature_index] -
                           (int64_t)model->means[class_index][feature_index];
      int32_t quadratic_term =
          (int32_t)((difference * difference * Q8_SCALE) /
                    model->variances[class_index][feature_index]);

      accumulator -=
          quadratic_term +
          log2_q8((uint32_t)model->variances[class_index][feature_index]);
    }

    scores[class_index] = accumulator;
  }

  return predict_multiclass_argmax(scores, BINARY_CLASS_COUNT);
}

/*
 * Trains each naive Bayes variant on the same generated data and folds the
 * predictions into an exit code. Returns an exit code from 0 to 128, with 1
 * added when argv[0] starts with a zero byte.
 */
int main(int argc, char **argv) {
  uint8_t feature_bits[SAMPLE_COUNT * FEATURE_COUNT];
  uint8_t feature_counts[SAMPLE_COUNT * FEATURE_COUNT];
  int32_t feature_values[SAMPLE_COUNT * FEATURE_COUNT];
  uint8_t binary_labels[SAMPLE_COUNT];
  uint8_t class_labels[SAMPLE_COUNT];
  struct BernoulliNaiveBayes bernoulli_model_branch = {{0}, {{0}}, {{0}}};
  struct BernoulliNaiveBayes bernoulli_model_branchless = {{0}, {{0}}, {{0}}};
  struct MultinomialNaiveBayes multinomial_model = {{0}, {{0}}, {0}};
  struct GaussianNaiveBayes gaussian_model_two_pass = {{0}, {{0}}, {{0}}};
  struct GaussianNaiveBayes gaussian_model_one_pass = {{0}, {{0}}, {{0}}};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    uint32_t bit_sum = 0;

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
      feature_bits[i * FEATURE_COUNT + feature_index] =
          (uint8_t)((seed >> 20) & 0x1u);
      feature_counts[i * FEATURE_COUNT + feature_index] =
          (uint8_t)((seed >> 16) & 0x7u);
      feature_values[i * FEATURE_COUNT + feature_index] =
          (int32_t)((seed >> 12) & REAL_MASK) - REAL_OFFSET;
      bit_sum += feature_bits[i * FEATURE_COUNT + feature_index];
    }

    binary_labels[i] = (uint8_t)(bit_sum >= 2u);
    class_labels[i] = (uint8_t)(bit_sum & 0x3u);
  }

  fit_bernoulli_branch(&bernoulli_model_branch, feature_bits, binary_labels,
                       SAMPLE_COUNT);
  fit_bernoulli_branchless(&bernoulli_model_branchless, feature_bits,
                           binary_labels, SAMPLE_COUNT);
  fit_multinomial(&multinomial_model, feature_counts, class_labels,
                  SAMPLE_COUNT);
  fit_gaussian_two_pass(&gaussian_model_two_pass, feature_values, binary_labels,
                        SAMPLE_COUNT);
  fit_gaussian_one_pass(&gaussian_model_one_pass, feature_values, binary_labels,
                        SAMPLE_COUNT);

  uint32_t digest = 0;

  for (size_t query_index = 0; query_index < QUERY_COUNT; ++query_index) {
    uint8_t binary_query[FEATURE_COUNT];
    uint8_t count_query[FEATURE_COUNT];
    int32_t real_query[FEATURE_COUNT];

    for (size_t feature_index = 0; feature_index < FEATURE_COUNT;
         ++feature_index) {
      binary_query[feature_index] =
          (uint8_t)((query_index >> feature_index) & 0x1u);
      count_query[feature_index] =
          feature_counts[(query_index + feature_index) * FEATURE_COUNT +
                         feature_index];
      real_query[feature_index] =
          feature_values[query_index * FEATURE_COUNT + feature_index];
    }

    digest = digest * DIGEST_MULTIPLIER +
             predict_bernoulli_product(&bernoulli_model_branch, binary_query);
    digest = digest * DIGEST_MULTIPLIER +
             predict_bernoulli_log(&bernoulli_model_branchless, binary_query);
    digest = digest * DIGEST_MULTIPLIER +
             predict_bernoulli_log_odds_lookup_table(&bernoulli_model_branch,
                                                     binary_query);
    digest = digest * DIGEST_MULTIPLIER +
             predict_multinomial_log(&multinomial_model, count_query);
    digest = digest * DIGEST_MULTIPLIER +
             predict_gaussian_score(&gaussian_model_two_pass, real_query);
    digest = digest * DIGEST_MULTIPLIER +
             predict_gaussian_score(&gaussian_model_one_pass, real_query);
  }

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
