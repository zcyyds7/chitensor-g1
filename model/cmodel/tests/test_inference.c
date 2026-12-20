// SPDX-License-Identifier: Apache-2.0
#include "chitensor/inference.h"

#include "check.h"

static struct ct_inference_tensor make_tensor(enum ct_inference_dtype dtype) {
    const uint32_t element_bytes = ct_inference_dtype_bytes(dtype);
    struct ct_inference_tensor value = {
        .dtype = dtype,
        .layout = CT_INFERENCE_ROW_MAJOR,
        .rank = 2,
        .shape = {2, 4},
        .stride_bytes = {element_bytes * 4, element_bytes},
        .bytes = element_bytes * 8,
        .shard_count = 1,
        .shard_index = 0,
        .contiguous = 1,
        .read_only = 1,
    };
    return value;
}

int main(void) {
    CHECK(ct_inference_dtype_bytes(CT_INFERENCE_BF16) == 2);
    CHECK(ct_inference_dtype_bytes((enum ct_inference_dtype)99) == 0);

    struct ct_inference_tensor input = make_tensor(CT_INFERENCE_INT8);
    struct ct_inference_tensor output = make_tensor(CT_INFERENCE_FP32);
    CHECK(ct_inference_validate_tensor(&input) == CT_STATUS_OK);
    CHECK(ct_inference_validate_tensor(&output) == CT_STATUS_OK);

    const struct ct_inference_quant_scale scale = {
        .values = (const float[]){1.0f},
        .count = 1,
        .axis = 0,
        .clamp_min = -127.0f,
        .clamp_max = 127.0f,
    };
    const struct ct_inference_tensor inputs[] = {input, input};
    const struct ct_inference_operator_desc op = {
        .operation = CT_INFERENCE_GEMM,
        .phase = CT_INFERENCE_PREFILL,
        .accumulation = CT_INFERENCE_FP32,
        .rounding = CT_INFERENCE_ROUND_NEAREST_EVEN,
        .compute_path = CT_INFERENCE_PATH_MATRIX,
        .inputs = inputs,
        .input_count = 2,
        .outputs = &output,
        .output_count = 1,
        .scales = &scale,
        .scale_count = 1,
        .matrix_m = 2,
        .matrix_n = 4,
        .matrix_k = 4,
    };
    CHECK(ct_inference_validate_operator(&op) == CT_STATUS_OK);

    const struct ct_inference_submission submission = {
        .phase = CT_INFERENCE_PREFILL,
        .owner = 1,
        .generation = 1,
        .tokens = 2,
        .operators = &op,
        .operator_count = 1,
        .scratchpad_bytes = 4096,
    };
    CHECK(ct_inference_validate_submission(&submission) == CT_STATUS_OK);

    struct ct_inference_submission missing_dmas = submission;
    missing_dmas.dma_count = 1;
    CHECK(ct_inference_validate_submission(&missing_dmas) == CT_STATUS_INVALID_ARGUMENT);

    struct ct_inference_tensor bad = input;
    bad.stride_bytes[0] = 0;
    CHECK(ct_inference_validate_tensor(&bad) == CT_STATUS_BOUNDS);
    return 0;
}
