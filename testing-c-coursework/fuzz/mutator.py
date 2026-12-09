#!/usr/bin/env python3
"""Run a small, reproducible mutation study in an isolated temporary copy."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MUTATIONS = [
    ("product.c", "quantity > product->stock", "quantity >= product->stock", "reserve_boundary"),
    ("product.c", "stock < 0 || price_cents < 0", "stock < 0", "negative_price"),
    ("pricing.c", "out->subtotal >= 10000", "out->subtotal > 10000", "coupon_boundary"),
    ("pricing.c", "discounted >= 5000 ? 0 : 499", "discounted > 5000 ? 0 : 499", "shipping_boundary"),
    ("pricing.c", "out->discount > out->subtotal", "out->discount >= out->subtotal", "discount_cap_equivalent"),
    ("auth.c", "user->locked_until = now + 600", "user->locked_until = now + 601", "lock_duration"),
    ("auth.c", "user->reset_expires = now + 900", "user->reset_expires = now + 901", "reset_duration"),
    ("auth.c", "now > user->reset_expires", "now >= user->reset_expires", "reset_expiry_boundary"),
    ("cart.c", "if (!cart || !product || quantity < 0)", "if (!cart || !product || quantity <= 0)", "cart_zero_quantity"),
    ("storage.c", "if (tmp.count > US_PRODUCTS_MAX)", "if (tmp.count >= US_PRODUCTS_MAX)", "load_full_capacity"),
    ("pricing.c", "tax_basis_points > 10000", "tax_basis_points >= 10000", "tax_maximum"),
    ("product.c", "product->stock -= quantity", "product->stock -= quantity + 1", "reserve_amount"),
]


def run(command, cwd):
    return subprocess.run(command, cwd=cwd, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=120)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", required=True, help="JSON report")
    args = parser.parse_args()
    report_path = Path(args.output).resolve()
    report = {"baseline": {}, "mutants": []}
    with tempfile.TemporaryDirectory(prefix="unishop-mutation-") as temp:
        tree = Path(temp) / "project"
        tree.mkdir()
        shutil.copy2(ROOT / "CMakeLists.txt", tree)
        for folder in ("src", "include", "tests"):
            shutil.copytree(ROOT / folder, tree / folder)
        build = tree / "build"
        configure = run(["cmake", "-S", str(tree), "-B", str(build), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug"], tree)
        if configure.returncode:
            raise RuntimeError(configure.stdout)
        compile_result = run(["cmake", "--build", str(build), "--clean-first"], tree)
        if compile_result.returncode:
            raise RuntimeError(compile_result.stdout)
        baseline = run(["ctest", "--test-dir", str(build), "--output-on-failure", "--no-tests=error"], tree)
        report["baseline"] = {"returncode": baseline.returncode, "output": baseline.stdout}
        if baseline.returncode:
            raise RuntimeError("Baseline tests failed:\n" + baseline.stdout)
        for filename, old, new, name in MUTATIONS:
            path = tree / "src" / filename
            original = path.read_text(encoding="utf-8")
            count = original.count(old)
            item = {"id": name, "file": "src/" + filename, "old": old, "new": new}
            if count != 1:
                item.update(status="not_applied", occurrences=count)
                report["mutants"].append(item)
                continue
            item["line"] = original[:original.index(old)].count("\n") + 1
            try:
                path.write_text(original.replace(old, new, 1), encoding="utf-8")
                compiled = run(["cmake", "--build", str(build), "--clean-first"], tree)
                if compiled.returncode:
                    item.update(status="build_error", build_output=compiled.stdout)
                else:
                    tested = run(["ctest", "--test-dir", str(build), "--output-on-failure", "--no-tests=error"], tree)
                    item.update(status="killed" if tested.returncode else "survived", test_output=tested.stdout)
            finally:
                path.write_text(original, encoding="utf-8")
            report["mutants"].append(item)
            print(f"{name}: {item['status']}", flush=True)
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
