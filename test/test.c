#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <strings.h>
#include "../src/bc-sskr.h"
#include "../src/sskr-errors.h"
#include "test-utils.h"

static void test1() {
    // size_t group_threshold = 1;
    // sskr_group_descriptor groups[] = {{1, 1}};
    // size_t groups_len = 1;
    // size_t input_indexes[] = {0};
    // size_t input_indexes_len = 1;

    // size_t group_threshold = 2;
    // sskr_group_descriptor groups[] = {{2, 3}, {3, 5}};
    // size_t groups_len = 2;
    // size_t input_indexes[] = {0, 2, 4, 5, 7};
    // size_t input_indexes_len = 5;

    size_t group_threshold = 2;
    sskr_group_descriptor groups[] = {{2, 3}, {3, 5}};
    size_t groups_len = 2;
    size_t input_indexes[] = {1, 2, 3, 5, 6};
    size_t input_indexes_len = 5;
    size_t expected_shard_count = sskr_count_shards(group_threshold, groups, groups_len);

    char* master_secret_str = "7daa851251002874e1a1995f0897e6b1";
    uint8_t* master_secret;
    size_t master_secret_len = hex_to_data(master_secret_str, &master_secret);
    size_t shard_len = 0;
    size_t expected_shard_len = master_secret_len + METADATA_LENGTH_BYTES;
    size_t buffer_len = 20 * expected_shard_len;
    uint8_t output[buffer_len];
    int shard_count = sskr_generate(group_threshold, groups, groups_len, master_secret, master_secret_len, &shard_len, output, buffer_len, NULL, fake_random);
    assert(shard_count == expected_shard_count);
    assert(shard_len == expected_shard_len);

    // printf("%d\n", shard_count);
    // printf("%ld\n", shard_len);
    // for(int i = 0; i < shard_count; i++) {
    //     char* s = data_to_hex(&output[i * shard_len], shard_len);
    //     printf("%s\n", s);
    //     free(s);
    // }

    const uint8_t* input[input_indexes_len];
    for(int i = 0; i < input_indexes_len; i++) {
        input[i] = &output[input_indexes[i] * shard_len];
    }
    size_t result_master_secret_max_len = 100;
    uint8_t result_master_secret[result_master_secret_max_len];
    int result_master_secret_len = sskr_combine(&input[0], shard_len, input_indexes_len, result_master_secret, result_master_secret_max_len);
    assert(result_master_secret_len == master_secret_len);
    assert(equal_uint8_buffers(master_secret, master_secret_len, result_master_secret, result_master_secret_len));

    // printf("%d\n", result_master_secret_len);
    // printf("%s\n", data_to_hex(result_master_secret, result_master_secret_len));
}

// Regression: a member count above SHAMIR_MAX_SHARE_COUNT must be rejected
// rather than silently generating shards from uninitialized stack memory.
static void test_regression_member_count_limit() {
    uint8_t master_secret[16] = {0};
    sskr_group_descriptor groups[] = {{2, 17}};
    size_t shard_len = 0;
    uint8_t output[(METADATA_LENGTH_BYTES + 16) * 17];
    int result = sskr_generate(1, groups, 1, master_secret, sizeof(master_secret), &shard_len, output, sizeof(output), NULL, fake_random);
    assert(result == SSKR_ERROR_INVALID_MEMBER_COUNT);
}

// Regression: more than SHAMIR_MAX_SHARE_COUNT groups must be rejected.
static void test_regression_group_count_limit() {
    uint8_t master_secret[16] = {0};
    sskr_group_descriptor groups[17];
    for(int i = 0; i < 17; i++) { groups[i].threshold = 1; groups[i].count = 1; }
    size_t shard_len = 0;
    uint8_t output[(METADATA_LENGTH_BYTES + 16) * 17];
    int result = sskr_generate(1, groups, 17, master_secret, sizeof(master_secret), &shard_len, output, sizeof(output), NULL, fake_random);
    assert(result == SSKR_ERROR_INVALID_GROUP_COUNT);
}

// Regression: an oversized serialized share must be rejected before its
// value is copied into sskr_shard.value[32] (stack buffer overflow).
static void test_regression_oversized_share() {
    uint8_t evil[100];
    memset(evil, 0x41, sizeof(evil));
    evil[2] = 0x00; // group_threshold 1, group_count 1
    evil[3] = 0x00; // group_index 0, member_threshold 1
    evil[4] = 0x00; // reserved nibble 0, member_index 0
    const uint8_t* input[1] = { evil };
    uint8_t buffer[64];
    int result = sskr_combine(input, sizeof(evil), 1, buffer, sizeof(buffer));
    assert(result == SSKR_ERROR_SECRET_TOO_LONG);
}

int main() {
    test1();
    test_regression_member_count_limit();
    test_regression_group_count_limit();
    test_regression_oversized_share();
}
