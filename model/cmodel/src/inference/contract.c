// SPDX-License-Identifier: Apache-2.0
#include "chitensor/inference.h"

#include <limits.h>

static bool valid_dtype(enum ct_inference_dtype dtype) {
    return dtype >= CT_INFERENCE_FP8_E4M3 && dtype <= CT_INFERENCE_INT32;
}

static bool valid_layout(enum ct_inference_layout layout) {
    return layout >= CT_INFERENCE_ROW_MAJOR && layout <= CT_INFERENCE_HEAD_MAJOR;
}

static bool valid_phase(enum ct_inference_phase phase) {
    return phase == CT_INFERENCE_PREFILL || phase == CT_INFERENCE_DECODE;
}

uint32_t ct_inference_dtype_bytes(enum ct_inference_dtype dtype) {
    switch (dtype) {
    case CT_INFERENCE_FP8_E4M3:
    case CT_INFERENCE_FP8_E5M2:
    case CT_INFERENCE_INT8:
        return 1;
    case CT_INFERENCE_BF16:
    case CT_INFERENCE_FP16:
        return 2;
    case CT_INFERENCE_TF32:
    case CT_INFERENCE_FP32:
    case CT_INFERENCE_INT32:
        return 4;
    }
    return 0;
}

enum ct_status ct_inference_validate_tensor(const struct ct_inference_tensor *tensor) {
    if (!tensor || !valid_dtype(tensor->dtype) || !valid_layout(tensor->layout) ||
        tensor->rank == 0 || tensor->rank > CT_INFERENCE_MAX_RANK ||
        tensor->shard_count == 0 || tensor->shard_index >= tensor->shard_count ||
        tensor->bytes == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    const uint64_t element_bytes = ct_inference_dtype_bytes(tensor->dtype);
    uint64_t extent = element_bytes;
    for (uint32_t i = 0; i < tensor->rank; ++i) {
        if (tensor->shape[i] == 0 || tensor->stride_bytes[i] == 0) {
            return CT_STATUS_BOUNDS;
        }
        const uint64_t terms = tensor->shape[i] - 1;
        if (terms > (UINT64_MAX - extent) / tensor->stride_bytes[i]) {
            return CT_STATUS_BOUNDS;
        }
        extent += terms * tensor->stride_bytes[i];
    }
    if (tensor->byte_offset > UINT64_MAX - tensor->bytes ||
        extent > tensor->bytes) {
        return CT_STATUS_BOUNDS;
    }
    if (tensor->contiguous) {
        uint64_t expected = element_bytes;
        for (uint32_t i = tensor->rank; i-- > 0;) {
            if (tensor->stride_bytes[i] != expected) {
                return CT_STATUS_INVALID_ARGUMENT;
            }
            if (i != 0 && tensor->shape[i] > UINT64_MAX / expected) {
                return CT_STATUS_BOUNDS;
            }
            expected *= tensor->shape[i];
        }
    }
    if (tensor->layout == CT_INFERENCE_TILE_64 && tensor->rank < 2) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    return CT_STATUS_OK;
}

static bool valid_rounding(enum ct_inference_rounding rounding) {
    return rounding >= CT_INFERENCE_ROUND_NEAREST_EVEN &&
           rounding <= CT_INFERENCE_ROUND_STOCHASTIC;
}

static bool valid_path(enum ct_inference_compute_path path) {
    return path >= CT_INFERENCE_PATH_VECTOR &&
           path <= CT_INFERENCE_PATH_MATRIX_VECTOR;
}

static bool has_quantized_input(const struct ct_inference_operator_desc *desc) {
    for (uint32_t i = 0; i < desc->input_count; ++i) {
        if (desc->inputs[i].dtype == CT_INFERENCE_FP8_E4M3 ||
            desc->inputs[i].dtype == CT_INFERENCE_FP8_E5M2 ||
            desc->inputs[i].dtype == CT_INFERENCE_INT8) {
            return true;
        }
    }
    return false;
}

enum ct_status ct_inference_validate_operator(
    const struct ct_inference_operator_desc *desc) {
    if (!desc || !valid_phase(desc->phase) || !valid_rounding(desc->rounding) ||
        !valid_path(desc->compute_path) || desc->input_count == 0 ||
        desc->input_count > CT_INFERENCE_MAX_IO || desc->output_count == 0 ||
        desc->output_count > CT_INFERENCE_MAX_IO || !desc->inputs ||
        !desc->outputs || !valid_dtype(desc->accumulation)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    for (uint32_t i = 0; i < desc->input_count; ++i) {
        enum ct_status status = ct_inference_validate_tensor(&desc->inputs[i]);
        if (status != CT_STATUS_OK) {
            return status;
        }
    }
    for (uint32_t i = 0; i < desc->output_count; ++i) {
        enum ct_status status = ct_inference_validate_tensor(&desc->outputs[i]);
        if (status != CT_STATUS_OK) {
            return status;
        }
    }
    if (has_quantized_input(desc) && (!desc->scales || desc->scale_count == 0)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    switch (desc->operation) {
    case CT_INFERENCE_GEMM:
        if (desc->input_count != 2 || desc->output_count != 1 ||
            desc->matrix_m == 0 || desc->matrix_n == 0 || desc->matrix_k == 0 ||
            (desc->compute_path != CT_INFERENCE_PATH_MATRIX &&
             desc->compute_path != CT_INFERENCE_PATH_MATRIX_VECTOR) ||
            (desc->accumulation != CT_INFERENCE_FP32 &&
             desc->accumulation != CT_INFERENCE_INT32 &&
             desc->accumulation != CT_INFERENCE_BF16)) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        break;
    case CT_INFERENCE_ATTENTION:
        if (desc->input_count < 3 || desc->output_count != 1 ||
            desc->head_count == 0 || desc->head_dim == 0 ||
            desc->compute_path != CT_INFERENCE_PATH_MATRIX_VECTOR) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        break;
    case CT_INFERENCE_RMSNORM:
    case CT_INFERENCE_LAYERNORM:
    case CT_INFERENCE_SOFTMAX:
    case CT_INFERENCE_ROPE:
    case CT_INFERENCE_REDUCE:
        if (desc->compute_path != CT_INFERENCE_PATH_VECTOR) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        break;
    case CT_INFERENCE_ELEMENTWISE:
    case CT_INFERENCE_QUANTIZE:
    case CT_INFERENCE_DEQUANTIZE:
        if (desc->compute_path == CT_INFERENCE_PATH_MATRIX) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        break;
    default:
        return CT_STATUS_INVALID_ARGUMENT;
    }
    return CT_STATUS_OK;
}

enum ct_status ct_inference_validate_dma(const struct ct_inference_dma_desc *desc,
                                        uint64_t scratchpad_bytes) {
    if (!desc || desc->bytes == 0 || desc->owner == 0 || desc->generation == 0 ||
        desc->direction > CT_INFERENCE_DMA_SCRATCHPAD_TO_HBM ||
        desc->destination_offset > scratchpad_bytes ||
        desc->bytes > scratchpad_bytes - desc->destination_offset ||
        desc->source_virtual_address > UINT64_MAX - desc->bytes) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    return CT_STATUS_OK;
}

enum ct_status ct_inference_validate_shards(
    const struct ct_inference_weight_shard *shards, uint32_t count) {
    if (!shards || count == 0 || count > 6) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    const uint32_t expected = count;
    for (uint32_t i = 0; i < count; ++i) {
        const struct ct_inference_weight_shard *shard = &shards[i];
        if (shard->shard_count != expected || shard->shard_index != i ||
            shard->stack >= 6 || shard->io_die >= 2 || shard->local_stack >= 3 ||
            shard->bytes == 0 || shard->stack_offset > UINT64_MAX - shard->bytes) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        if (shard->stack != (uint8_t)(2 * shard->local_stack + shard->io_die)) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
    }
    return CT_STATUS_OK;
}

enum ct_status ct_inference_validate_kv_cache(
    const struct ct_inference_kv_cache *cache) {
    if (!cache || !valid_dtype(cache->dtype) || !valid_layout(cache->layout) ||
        cache->layers == 0 || cache->heads == 0 || cache->head_dim == 0 ||
        cache->page_tokens == 0 || cache->token_capacity == 0 ||
        cache->tokens_present > cache->token_capacity || !cache->shards ||
        cache->shard_count == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (cache->dtype != CT_INFERENCE_FP8_E4M3 &&
        cache->dtype != CT_INFERENCE_FP8_E5M2 && cache->dtype != CT_INFERENCE_BF16 &&
        cache->dtype != CT_INFERENCE_FP16) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    return ct_inference_validate_shards(cache->shards, cache->shard_count);
}

enum ct_status ct_inference_validate_submission(
    const struct ct_inference_submission *submission) {
    if (!submission || !valid_phase(submission->phase) || submission->owner == 0 ||
        submission->generation == 0 || submission->tokens == 0 ||
        submission->operator_count == 0 || !submission->operators ||
        submission->scratchpad_bytes == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    for (uint32_t i = 0; i < submission->operator_count; ++i) {
        const struct ct_inference_operator_desc *op = &submission->operators[i];
        if (op->phase != submission->phase) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        enum ct_status status = ct_inference_validate_operator(op);
        if (status != CT_STATUS_OK) {
            return status;
        }
    }
    if (submission->dma_count != 0 && !submission->dmas) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    for (uint32_t i = 0; i < submission->dma_count; ++i) {
        enum ct_status status = ct_inference_validate_dma(&submission->dmas[i],
                                                           submission->scratchpad_bytes);
        if (status != CT_STATUS_OK) {
            return status;
        }
        if (submission->dmas[i].generation != submission->generation ||
            submission->dmas[i].owner != submission->owner) {
            return CT_STATUS_STALE_GENERATION;
        }
    }
    if (submission->weight_shard_count != 0) {
        enum ct_status status = ct_inference_validate_shards(
            submission->weights, submission->weight_shard_count);
        if (status != CT_STATUS_OK) {
            return status;
        }
    }
    if (submission->kv_cache) {
        return ct_inference_validate_kv_cache(submission->kv_cache);
    }
    return CT_STATUS_OK;
}
