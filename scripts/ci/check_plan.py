"""Check plan consistency, never product readiness or foundry signoff."""
from graphlib import TopologicalSorter
from pathlib import Path
import re

import yaml


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_layout(roots, modules):
    source = ROOT / "model/cmodel/src"
    planned = {source / name for name in modules}
    require(len(planned) == len(modules), "Duplicate C-model module")
    leaves = {p for p in source.rglob("*") if p.is_dir() and not any(q.is_dir() for q in p.iterdir())}
    # These four directories were the first draft's cache-client placeholders.
    # Keep them empty during migration, but do not let them force four copies of
    # the shared cache implementation back into the module manifest.
    legacy_cache_clients = {
        source / "memory/cache/l1i",
        source / "memory/cache/l1s",
        source / "memory/cache/l1v",
        source / "memory/cache/l2",
    }
    for alias in legacy_cache_clients:
        if alias in leaves:
            require(not any(alias.iterdir()), f"Legacy cache alias is no longer empty: {alias}")
            leaves.remove(alias)
    shared_cache = source / "memory/cache"
    if shared_cache.is_dir() and all(not any(alias.iterdir()) for alias in legacy_cache_clients if alias.is_dir()):
        leaves.add(shared_cache)
    require(leaves == planned, f"C-model layout mismatch: {leaves ^ planned}")
    paths = {ROOT / name for name in roots}
    top = {p.relative_to(ROOT).parts[0] for p in paths}
    for entry in ROOT.iterdir():
        if entry.is_dir() and not entry.name.startswith(".") and entry.name not in {"build", "out", "docs"}:
            require(entry.name in top, f"Unregistered project directory: {entry.name}")
    for name in top:
        for marker in (ROOT / name).rglob(".gitkeep"):
            require(any(parent in paths for parent in marker.parents), f"Unplanned leaf: {marker.parent}")
            require(all(p == marker for p in marker.parent.iterdir()), f"Redundant marker: {marker}")


def check_documents(version, stages):
    folders = (ROOT, ROOT / "docs", ROOT / "model/cmodel")
    docs = {doc for folder in folders for doc in folder.glob("*.md")}
    pairs = {doc.with_name(doc.name.replace(".zh-CN.md", ".md")) for doc in docs}
    required = {ROOT / "README.md", ROOT / "SPEC.md", ROOT / "model/cmodel/README.md",
                ROOT / "docs/00-overview.md"}
    require(required <= pairs, f"Missing documents: {required - pairs}")
    for english in pairs:
        chinese = english.with_suffix(".zh-CN.md")
        require(english in docs and chinese in docs, f"Missing translation for {english}")
        signatures = []
        for doc, other in ((english, chinese), (chinese, english)):
            content = read(doc)
            links = re.findall(r"\]\(([^)]+)\)", content)
            require(other.name in links, f"Missing language switch in {doc}")
            for link in links:
                if not link.startswith(("https://", "http://", "#")):
                    require((doc.parent / link.split("#")[0]).exists(), f"Broken link in {doc}: {link}")
            if english.name in {"SPEC.md", "00-overview.md"}:
                require(f"**{version} " in content, f"Version mismatch in {doc}")
            if english.name == "00-overview.md":
                documented = re.findall(r"^\| (M\d+[A-Z]?) \|", content, re.MULTILINE)
                require(sorted(stages) == sorted(documented), f"Stage table mismatch in {doc}")
            signatures.append((
                sorted(link.replace(".zh-CN.md", ".md") for link in links),
                re.findall(r"^#+ ", content, re.MULTILINE),
                re.findall(r"\d+\.\d+", content),
                re.findall(r"^\| [0-9].*$", content, re.MULTILINE) if english.name == "02-memory.md" else [],
                re.findall(r"```(?:text|sh)\n([\s\S]*?)```", content),
            ))
        require(signatures[0] == signatures[1], f"Bilingual content mismatch: {english}")
    return len(pairs)


def main():
    cfg = yaml.safe_load(read("arch/params/g1.yaml"))
    plan = yaml.safe_load(read("flows/plan.yaml"))
    isa = yaml.safe_load(read("arch/isa/ctm.yaml"))
    version = cfg["architecture_version"]
    require(version == plan["version"] == isa["version"], "Plan, ISA and parameter versions differ")
    require(plan["targets"]["g1_c"]["count"] == cfg["compute"]["chiplets"], "G1-C count")
    require(plan["targets"]["g1_i"]["count"] == cfg["memory"]["io_dies"], "G1-I count")
    require(plan["targets"]["hbm"]["count"] == cfg["memory"]["hbm3e_stacks"], "HBM count")
    power = cfg["silicon_target"]
    budgets = [value for key, value in power.items() if key.endswith("_budget_w")]
    require(sum(budgets) == power["max_board_power_w"], "Board power allocation does not balance")
    stages = plan["stages"]
    graph = {name: stage["needs"] for name, stage in stages.items()}
    ancestors = {}
    roots = set()
    for name in TopologicalSorter(graph).static_order():
        require(name in stages, f"Unknown dependency: {name}")
        stage = stages[name]
        for key in ("owner", "roots", "evidence"):
            require(stage.get(key), f"{name} missing {key}")
        ancestors[name] = set()
        for parent in stage["needs"]:
            ancestors[name].add(parent)
            ancestors[name].update(ancestors[parent])
        for root in stage["roots"]:
            path = (ROOT / root).resolve()
            require(path.is_relative_to(ROOT) and path.is_dir(), f"{name} missing directory {root}")
            roots.add(root)
    for gate, predecessors in {
        "M5": {"M4A", "M4B", "M4C"},
        "M6": {"M5"},
        "M7": {"M6"},
        "M8": {"M7"},
        "M9": {"M8"},
        "M10": set(stages) - {"M10"},
    }.items():
        require(predecessors <= ancestors[gate], f"{gate} bypasses required review stages")
    modules = plan["cmodel_modules"]
    check_layout(roots, modules)
    pairs = check_documents(version, stages)
    print(f"Plan consistent: {len(stages)} stages, {len(roots)} source roots, "
          f"{len(modules)} C-model modules, {pairs} bilingual document pairs")
    print("Checks structure and references only. No review stage approved.")


if __name__ == "__main__":
    main()
