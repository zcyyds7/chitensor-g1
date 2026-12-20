// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_INFERENCE_H
#define CHITENSOR_INFERENCE_H

#include <stdbool.h>
#include <stdint.h>

#include "chitensor/status.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { CT_INFERENCE_MAX_RANK = 8, CT_INFERENCE_MAX_IO = 8 };

enum ct_inference_dtype {
    CT_INFERENCE_FP8_E4M3 = 0,
    CT_INFERENCE_FP8_E5M2 = 1,
    CT_INFERENCE_BF16 = 2,
    CT_INFERENCE_FP16 = 3,
    CT_INFERENCE_TF32 = 4,
    CT_INFERENCE_FP32 = 5,
    CT_INFERENCE_INT8 = 6,
    CT_INFERENCE_INT32 = 7
};

enum ct_inference_layout {
    CT_INFERENCE_ROW_MAJOR = 0,
    CT_INFERENCE_COL_MAJOR = 1,
    CT_INFERENCE_TILE_64 = 2,
    CT_INFERENCE_BLOCKED_32 = 3,
    CT_INFERENCE_HEAD_MAJOR = 4
};

enum ct_inference_operator {
    CT_INFERENCE_GEMM = 0,
    CT_INFERENCE_ATTENTION = 1,
    CT_INFERENCE_RMSNORM = 2,
    CT_INFERENCE_LAYERNORM = 3,
    CT_INFERENCE_SOFTMAX = 4,
    CT_INFERENCE_ROPE = 5,
    CT_INFERENCE_ELEMENTWISE = 6,
    CT_INFERENCE_REDUCE = 7,
    CT_INFERENCE_QUANTIZE = 8,
    CT_INFERENCE_DEQUANTIZE = 9
};

enum ct_inference_phase {
    CT_INFERENCE_PREFILL = 0,
    CT_INFERENCE_DECODE = 1
};

enum ct_inference_rounding {
    CT_INFERENCE_ROUND_NEAREST_EVEN = 0,
    CT_INFERENCE_ROUND_TOWARD_ZERO = 1,
    CT_INFERENCE_ROUND_STOCHASTIC = 2
};

enum ct_inference_compute_path {
    CT_INFERENCE_PATH_VECTOR = 1,
    CT_INFERENCE_PATH_MATRIX = 2,
    CT_INFERENCE_PATH_MATRIX_VECTOR = 3
};

enum ct_inference_dma_direction {
    CT_INFERENCE_DMA_HOST_TO_SCRATCHPAD = 0,
    CT_INFERENCE_DMA_HBM_TO_SCRATCHPAD = 1,
    CT_INFERENCE_DMA_SCRATCHPAD_TO_HBM = 2
};

struct ct_inference_quant_scale {
    const float *values;
    uint32_t count;
    uint8_t axis;
    float clamp_min;
    float clamp_max;
};

struct ct_inference_tensor {
    enum ct_inference_dtype dtype;
    enum ct_inference_layout layout;
    uint32_t rank;
    uint64_t shape[CT_INFERENCE_MAX_RANK];
    uint64_t stride_bytes[CT_INFERENCE_MAX_RANK];
    uint64_t byte_offset;
    uint64_t bytes;
    uint32_t shard_count;
    uint32_t shard_index;
    uint8_t contiguous;
    uint8_t read_only;
};

struct ct_inference_operator_desc {
    enum ct_inference_operator operation;
    enum ct_inference_phase phase;
    enum ct_inference_dtype accumulation;
    enum ct_inference_rounding rounding;
    enum ct_inference_compute_path compute_path;
    const struct ct_inference_tensor *inputs;
    uint32_t input_count;
    const struct ct_inference_tensor *outputs;
    uint32_t output_count;
    const struct ct_inference_quant_scale *scales;
    uint32_t scale_count;
    uint32_t matrix_m;
    uint32_t matrix_n;
    uint32_t matrix_k;
    uint32_t head_count;
    uint32_t head_dim;
    uint32_t epilogue_flags;
};

struct ct_inference_dma_desc {
    enum ct_inference_dma_direction direction;
    uint64_t source_virtual_address;
    uint64_t destination_offset;
    uint64_t bytes;
    uint32_t owner;
    uint32_t generation;
};

/* A shard describes one physically contiguous HBM fragment. A tensor may use
 * several shards and the runtime must preserve shard_index ordering. */
struct ct_inference_weight_shard {
    uint32_t shard_index;
    uint32_t shard_count;
    uint8_t stack;
    uint8_t io_die;
    uint8_t local_stack;
    uint64_t stack_offset;
    uint64_t bytes;
};

struct ct_inference_kv_cache {
    enum ct_inference_dtype dtype;
    enum ct_inference_layout layout;
    uint32_t layers;
    uint32_t heads;
    uint32_t head_dim;
    uint32_t page_tokens;
    uint64_t token_capacity;
    uint64_t tokens_present;
    const struct ct_inference_weight_shard *shards;
    uint32_t shard_count;
};

struct ct_inference_submission {
    enum ct_inference_phase phase;
    uint32_t owner;
    uint32_t generation;
    uint64_t tokens;
    const struct ct_inference_operator_desc *operators;
    uint32_t operator_count;
    const struct ct_inference_dma_desc *dmas;
    uint32_t dma_count;
    const struct ct_inference_weight_shard *weights;
    uint32_t weight_shard_count;
    const struct ct_inference_kv_cache *kv_cache;
    uint64_t scratchpad_bytes;
};

uint32_t ct_inference_dtype_bytes(enum ct_inference_dtype dtype);
enum ct_status ct_inference_validate_tensor(const struct ct_inference_tensor *tensor);
enum ct_status ct_inference_validate_operator(
    const struct ct_inference_operator_desc *desc);
enum ct_status ct_inference_validate_dma(const struct ct_inference_dma_desc *desc,
                                        uint64_t scratchpad_bytes);
enum ct_status ct_inference_validate_shards(
    const struct ct_inference_weight_shard *shards, uint32_t count);
enum ct_status ct_inference_validate_kv_cache(
    const struct ct_inference_kv_cache *cache);
enum ct_status ct_inference_validate_submission(
    const struct ct_inference_submission *submission);

#ifdef __cplusplus
}
#endif
#endif
