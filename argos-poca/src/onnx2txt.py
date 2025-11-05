#!/usr/bin/env python3
import onnx
import numpy as np
import argparse

def detect_action_type(model):
    """
    Detect among DANDELION, DAISY, LILLY, TULIP, CYCLAMEN:
      - DANDELION: has 'mu.weight'
      - CYCLAMEN: has any LSTM initializer
      - DAISY/LILLY/TULIP: based on seq_layers.0.weight shape
    """
    has_mu = False
    has_lstm = False
    has_branches = False
    seq0_shape = None

    for init in model.graph.initializer:
        name = init.name
        dims = tuple(init.dims)
        if "mu.weight" in name:
            has_mu = True
        if "lstm.weight_ih_l0" in name or "LSTM" in name:
            has_lstm = True
        if "branches.0.weight" in name or "seq_layers.0.weight" in name:
            has_branches = True
        if "seq_layers.0.weight" in name:
            seq0_shape = dims

    if has_mu:
        return "DANDELION"
    if has_lstm:
        return "CYCLAMEN"
    if has_branches:
        if seq0_shape == (512, 24): return "DAISY"
        if seq0_shape == (512, 4):  return "LILLY"
        if seq0_shape == (128, 4):  return "TULIP"
        return "DAISY"
    return "UNKNOWN"

def extract_weights(onnx_path, output_file):
    model = onnx.load(onnx_path)
    net_type = detect_action_type(model)
    print(f"\n🔍 Detected Net Type: {net_type}")

    # Load all initializers into a dict
    weights = {}
    for init in model.graph.initializer:
        arr = np.frombuffer(init.raw_data, dtype=np.float32).reshape(init.dims)
        # Squeeze leading 1 if present
        if arr.ndim > 1 and arr.shape[0] == 1:
            arr = arr.squeeze(0)
        weights[init.name] = arr
        print(f"  ✅ {init.name} => {arr.shape}")

    # ---- Minimal DANDELION patch: ensure mu/log_std tensors are present ----
    if net_type == "DANDELION":
        # 1) mu.bias (2,) — synthesize zeros if missing
        has_mu_w = any(n.endswith("mu.weight") and v.shape == (2, 512) for n, v in weights.items())
        has_mu_b = any(n.endswith("mu.bias")   and v.shape == (2,)      for n, v in weights.items())
        if has_mu_w and not has_mu_b:
            print("  ⚠️  Synthesizing missing mu.bias as zeros (2,)")
            weights["mu.bias"] = np.zeros((2,), dtype=np.float32)

        # 2) log_std.weight (2,512)
        has_ls_w = any(("log_std" in n and n.endswith("weight") and v.shape == (2, 512)) for n, v in weights.items())
        if not has_ls_w:
            # Try to find a log_sigma / logstd vector of length 2 and expand across 512 columns
            log_sigma_name = None
            vec = None
            for n, v in weights.items():
                if v.shape in [(2,), (1, 2)] and any(k in n for k in ["log_sigma", "logstd", "log_std"]):
                    log_sigma_name = n
                    vec = v.reshape(-1)
                    break
            if vec is not None and vec.shape[0] == 2:
                print(f"  ⚠️  Expanding {log_sigma_name} -> log_std.weight (2,512)")
                weights["log_std.weight"] = np.tile(vec.reshape(2, 1), (1, 512)).astype(np.float32)
            else:
                # As a last resort, if mu.weight exists we can synthesize a neutral log_std of zeros
                if has_mu_w:
                    print("  ⚠️  Synthesizing neutral log_std.weight as zeros (2,512)")
                    weights["log_std.weight"] = np.zeros((2, 512), dtype=np.float32)

        # 3) log_std.bias (2,) — some exports omit it; default to zeros if missing
        has_ls_b = any(("log_std" in n and n.endswith("bias") and v.shape == (2,)) for n, v in weights.items())
        if not has_ls_b:
            print("  ⚠️  Synthesizing missing log_std.bias as zeros (2,)")
            weights["log_std.bias"] = np.zeros((2,), dtype=np.float32)

    with open(output_file, "w") as f:
        # First line = network type
        f.write(f"{net_type}\n")

        if net_type == "CYCLAMEN":
            #
            # 1) fc1.weight  -> shape (128,4)
            #
            fc1_w = next((n for n,v in weights.items() if v.shape == (128,4)), None)
            if fc1_w is None:
                raise RuntimeError("Missing fc1.weight (expected shape (128,4))")
            arr = weights[fc1_w]
            f.write(f"{fc1_w} 2 128 4\n")
            np.savetxt(f, arr.flatten(), fmt="%.6f")

            #
            # 2) fc1.bias    -> shape (128,)
            #
            fc1_b = next((n for n,v in weights.items() if v.shape == (128,)), None)
            if fc1_b is None:
                raise RuntimeError("Missing fc1.bias (expected shape (128,))")
            arr = weights[fc1_b]
            f.write(f"{fc1_b} 1 128\n")
            np.savetxt(f, arr.flatten(), fmt="%.6f")

            #
            # 3) LSTM weights:
            #    weight_ih_l0 -> shape (256,128)
            #    weight_hh_l0 -> shape (256,64)
            #
            ih_candidates = [n for n,v in weights.items() if v.shape == (256,128)]
            hh_candidates = [n for n,v in weights.items() if v.shape == (256,64)]
            if not ih_candidates or not hh_candidates:
                raise RuntimeError(
                    f"Missing LSTM weight mats: "
                    f"found ih={ih_candidates}, hh={hh_candidates}"
                )
            ih_w = next((n for n in ih_candidates if "ih" in n.lower()), ih_candidates[0])
            hh_w = next((n for n in hh_candidates if "hh" in n.lower()), hh_candidates[0])
            for key,name,shape in [
                ("lstm.weight_ih_l0", ih_w, (256,128)),
                ("lstm.weight_hh_l0", hh_w, (256,64))
            ]:
                arr = weights[name]
                f.write(f"{key} 2 {shape[0]} {shape[1]}\n")
                np.savetxt(f, arr.flatten(), fmt="%.6f")

            #
            # 4) LSTM biases:
            #    bias_ih_l0 -> length 256
            #    bias_hh_l0 -> length 256
            #    or combined vector of length 512 (split in half)
            #
            ih_b = next((v for n,v in weights.items()
                         if "bias_ih_l0" in n and v.shape == (256,)), None)
            hh_b = next((v for n,v in weights.items()
                         if "bias_hh_l0" in n and v.shape == (256,)), None)
            if ih_b is None or hh_b is None:
                # look for combined length-512 bias
                combined = next((v for n,v in weights.items() if v.shape == (512,)), None)
                if combined is None:
                    raise RuntimeError("Missing LSTM bias vectors (need two×256 or one×512)")
                ih_b = combined[:256]
                hh_b = combined[256:]
            f.write("lstm.bias_ih_l0 1 256\n")
            np.savetxt(f, ih_b.flatten(), fmt="%.6f")
            f.write("lstm.bias_hh_l0 1 256\n")
            np.savetxt(f, hh_b.flatten(), fmt="%.6f")

            #
            # 5) Final FC (action head):
            #    out.weight -> shape (6,64)
            #    out.bias   -> shape (6,)
            #
            out_w = next((n for n,v in weights.items() if v.shape == (6,64)), None)
            out_b = next((n for n,v in weights.items() if v.shape == (6,)),    None)
            if out_w is None or out_b is None:
                raise RuntimeError("Missing out.weight (6×64) or out.bias (6)")
            arr = weights[out_w]
            f.write(f"{out_w} 2 6 64\n")
            np.savetxt(f, arr.flatten(), fmt="%.6f")
            arr = weights[out_b]
            f.write(f"{out_b} 1 6\n")
            np.savetxt(f, arr.flatten(), fmt="%.6f")

        else:
            # Fallback: dump every initializer (after the DANDELION patch possibly added tensors)
            for name, arr in weights.items():
                f.write(f"{name} {arr.ndim}")
                for d in arr.shape:
                    f.write(f" {d}")
                f.write("\n")
                np.savetxt(f, arr.flatten(), fmt="%.6f")

    print(f"\n✅ Saved {net_type} weights to {output_file}")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("net_name", help="Path to the ONNX model (without .onnx)")
    args = p.parse_args()
    extract_weights(args.net_name + ".onnx", args.net_name + ".txt")