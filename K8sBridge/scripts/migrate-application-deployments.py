#!/usr/bin/env python3
"""Replace legacy HybriSim HTTP listeners in application simulation manifests.

The migration is deliberately destructive for the active simulation manifests:
their original versions are archived under deploy/deprecated/pre-bridge and the
current paths become Bridge-only. Direct manifests are never modified.

PyYAML is used because TrainTicket's generated manifests are large enough that
line-oriented rewriting is unsafe. The script is idempotent: once an archive
exists it remains the source of truth for subsequent renders.
"""

from __future__ import annotations

import argparse
import copy
import re
import shutil
from pathlib import Path
from typing import Any, Iterable

import yaml


BRIDGE_HTTP = (
    "http://hybrisim-k8s-bridge.hybrisim-bridge.svc.cluster.local:8080"
)
LEGACY_TT_URL = re.compile(
    r"^http://\$\(HYBRISIM_HOST\):\d+(?P<path>/.*)?$"
)
SOCK_CALLERS = {
    "CATALOGUE_URL": "front-end",
    "CARTS_URL": "front-end",
    "ORDERS_URL": "front-end",
    "USER_URL": "front-end",
    "HATEAOS_URL": "front-end",
    "ORDERS_CARTS_URL": "orders",
    "ORDERS_USER_URL": "orders",
    "PAYMENT_URL": "orders",
    "SHIPPING_URL": "orders",
}
SOCK_SERVICES = {
    "front-end",
    "carts",
    "catalogue",
    "orders",
    "payment",
    "shipping",
    "queue-master",
    "user",
}


def _load_documents(path: Path) -> list[dict[str, Any]]:
    with path.open("r", encoding="utf-8") as stream:
        return [document for document in yaml.safe_load_all(stream) if document]


def _dump_documents(path: Path, documents: Iterable[dict[str, Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as stream:
        yaml.safe_dump_all(
            list(documents),
            stream,
            explicit_start=False,
            default_flow_style=False,
            sort_keys=False,
            allow_unicode=True,
            width=120,
        )


def _archive(active: Path, archive: Path) -> Path:
    if archive.exists():
        return archive
    if not active.is_file():
        raise RuntimeError(f"required deployment file is missing: {active}")
    archive.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(active, archive)
    return archive


def _strip_generated_annotation(document: dict[str, Any]) -> None:
    metadata = document.get("metadata")
    if not isinstance(metadata, dict):
        return
    annotations = metadata.get("annotations")
    if not isinstance(annotations, dict):
        return
    annotations.pop("kubectl.kubernetes.io/last-applied-configuration", None)
    if not annotations:
        metadata.pop("annotations", None)


def _make_cluster_ip(document: dict[str, Any]) -> None:
    if document.get("kind") != "Service":
        return
    spec = document.get("spec")
    if not isinstance(spec, dict) or spec.get("type") != "NodePort":
        return
    spec["type"] = "ClusterIP"
    spec.pop("externalTrafficPolicy", None)
    spec.pop("healthCheckNodePort", None)
    spec.pop("allocateLoadBalancerNodePorts", None)
    for port in spec.get("ports", []):
        if isinstance(port, dict):
            port.pop("nodePort", None)


def _target_from_env_name(name: str) -> str | None:
    if not name.startswith("TS_") or not name.endswith("_URL"):
        return None
    return name[:-4].lower().replace("_", "-")


def _bridge_url(caller: str, target: str, remainder: str) -> str:
    if remainder and not remainder.startswith("/"):
        raise RuntimeError(f"invalid HTTP path remainder: {remainder!r}")
    return f"{BRIDGE_HTTP}/v1/intercept/{caller}/{target}{remainder}"


def _rewrite_train_ticket_deployment(
    document: dict[str, Any], services: set[str]
) -> int:
    if document.get("kind") != "Deployment":
        return 0
    caller = document.get("metadata", {}).get("name")
    if not isinstance(caller, str) or not caller:
        raise RuntimeError("TrainTicket Deployment is missing metadata.name")

    rewrites = 0
    containers = (
        document.get("spec", {})
        .get("template", {})
        .get("spec", {})
        .get("containers", [])
    )
    for container in containers:
        env = container.get("env")
        if not isinstance(env, list):
            continue
        replacement = []
        for entry in env:
            if not isinstance(entry, dict):
                replacement.append(entry)
                continue
            name = entry.get("name", "")
            if name == "HYBRISIM_HOST":
                continue
            value = entry.get("value")
            if not isinstance(value, str) or "HYBRISIM_HOST" not in value:
                replacement.append(entry)
                continue
            match = LEGACY_TT_URL.fullmatch(value)
            if match is None:
                raise RuntimeError(
                    f"unsupported legacy URL in {caller}/{name}: {value}"
                )
            original_path = match.group("path") or ""
            pieces = original_path.lstrip("/").split("/", 1) if original_path else []
            if pieces and pieces[0] in services:
                target = pieces[0]
                remainder = "/" + pieces[1] if len(pieces) == 2 else ""
            else:
                target = _target_from_env_name(str(name))
                remainder = original_path
            if target not in services:
                raise RuntimeError(
                    f"cannot map {caller}/{name} to a deployed Service (target={target!r})"
                )
            updated = copy.deepcopy(entry)
            updated["value"] = _bridge_url(caller, target, remainder)
            replacement.append(updated)
            rewrites += 1
        container["env"] = replacement
    return rewrites


def migrate_train_ticket(root: Path) -> None:
    deploy = root / "deployment"
    archive_root = deploy / "deprecated" / "pre-bridge"
    total_rewrites = 0
    for filename in (
        "train-ticket-simulation.yaml",
        "train-ticket-simulation-multi.yaml",
    ):
        active = deploy / filename
        source = _archive(active, archive_root / filename)
        documents = _load_documents(source)
        services = {
            document.get("metadata", {}).get("name")
            for document in documents
            if document.get("kind") == "Service"
        }
        services.discard(None)

        output = []
        manifest_rewrites = 0
        for document in documents:
            if (
                document.get("kind") == "ConfigMap"
                and document.get("metadata", {}).get("name")
                == "hybrisim-simulation-config"
            ):
                continue
            _strip_generated_annotation(document)
            _make_cluster_ip(document)
            manifest_rewrites += _rewrite_train_ticket_deployment(
                document, services
            )
            output.append(document)
        if manifest_rewrites == 0:
            raise RuntimeError(f"no legacy URLs were found in {source}")
        _dump_documents(active, output)
        total_rewrites += manifest_rewrites
        print(
            f"migrated {active}: {manifest_rewrites} downstream URLs, "
            f"{len(output)} resources"
        )
    print(f"TrainTicket migration complete: {total_rewrites} URLs")


def _sock_service_patch() -> str:
    names = "(" + "|".join(sorted(SOCK_SERVICES)) + ")"
    return f"""  - target:
      version: v1
      kind: Service
      name: '{names}'
    patch: |-
      - op: replace
        path: /spec/type
        value: ClusterIP
      - op: remove
        path: /spec/ports/0/nodePort
"""


def _sock_kustomization(resources: str, prefix: str = "") -> str:
    return f"""apiVersion: kustomize.config.k8s.io/v1beta1
kind: Kustomization
namespace: sock-shop
resources:
{resources}patches:
{prefix}{_sock_service_patch()}"""


def _rewrite_sock_config(source: Path, active: Path) -> None:
    documents = _load_documents(source)
    if len(documents) != 1 or documents[0].get("kind") != "ConfigMap":
        raise RuntimeError(f"unexpected Sock Shop simulation config: {source}")
    data = documents[0].get("data")
    if not isinstance(data, dict):
        raise RuntimeError(f"Sock Shop ConfigMap has no data: {source}")
    rewrites = 0
    for name, caller in SOCK_CALLERS.items():
        value = data.get(name)
        if not isinstance(value, str):
            raise RuntimeError(f"Sock Shop ConfigMap is missing {name}")
        match = re.fullmatch(r"http://[^/]+(?P<path>/.*)", value)
        if match is None:
            raise RuntimeError(f"unsupported Sock Shop legacy URL {name}={value}")
        original_path = match.group("path")
        pieces = original_path.lstrip("/").split("/", 1)
        target = pieces[0]
        if target not in SOCK_SERVICES:
            raise RuntimeError(f"unknown Sock Shop target in {name}: {target}")
        remainder = "/" + pieces[1] if len(pieces) == 2 else ""
        data[name] = _bridge_url(caller, target, remainder)
        rewrites += 1
    _dump_documents(active, documents)
    print(f"migrated {active}: {rewrites} downstream URLs")


def migrate_sock_shop(root: Path) -> None:
    deploy = root / "deploy"
    archive_root = deploy / "deprecated" / "pre-bridge"
    config_source = _archive(
        deploy / "simulation-config.yaml",
        archive_root / "simulation-config.yaml",
    )
    multi_source = _archive(
        deploy / "simulation-multi" / "kustomization.yaml",
        archive_root / "simulation-multi-kustomization.yaml",
    )
    _rewrite_sock_config(config_source, deploy / "simulation-config.yaml")

    single = _sock_kustomization(
        "  - ../simulation-config.yaml\n  - ../sock-shop.yaml\n"
    )
    single_path = deploy / "simulation" / "kustomization.yaml"
    single_path.parent.mkdir(parents=True, exist_ok=True)
    single_path.write_text(single, encoding="utf-8", newline="\n")

    multi = multi_source.read_text(encoding="utf-8")
    if not multi.endswith("\n"):
        multi += "\n"
    if "path: /spec/ports/0/nodePort" not in multi:
        if "patches:\n" not in multi:
            multi += "patches:\n"
        multi += _sock_service_patch()
    (deploy / "simulation-multi" / "kustomization.yaml").write_text(
        multi, encoding="utf-8", newline="\n"
    )
    _rewrite_sock_deploy_scripts(deploy)
    print("Sock Shop migration complete")


def _replace_once(path: Path, before: str, after: str) -> None:
    text = path.read_text(encoding="utf-8")
    count = text.count(before)
    if count != 1:
        raise RuntimeError(
            f"expected exactly one deployment-script fragment in {path}; found {count}"
        )
    path.write_text(text.replace(before, after), encoding="utf-8", newline="\n")


def _rewrite_sock_deploy_scripts(deploy: Path) -> None:
    script = deploy / "deploy.sh"
    text = script.read_text(encoding="utf-8")
    old_apply = """  kubectl apply -f "$SCRIPT_DIR/simulation-config.yaml"
  kubectl apply -f "$SCRIPT_DIR/sock-shop.yaml"
"""
    new_apply = """  kubectl kustomize --load-restrictor LoadRestrictionsNone "$SCRIPT_DIR/simulation" |
    kubectl apply -f -
"""
    if old_apply in text:
        text = text.replace(old_apply, new_apply, 1)
    elif "$SCRIPT_DIR/simulation" not in text:
        raise RuntimeError(f"cannot identify simulation deploy block in {script}")
    text = text.replace(
        'simulation) echo "mode=simulation url=http://$NODE_IP:30001" ;;',
        'simulation) echo "mode=simulation entry=HybriSim-Bridge" ;;',
    )
    text = text.replace(
        '    echo "mode=simulation url=http://$NODE_IP:30001"',
        '    echo "mode=simulation entry=HybriSim-Bridge"',
    )
    script.write_text(text, encoding="utf-8", newline="\n")

    multi_script = deploy / "deploy-multi.sh"
    text = multi_script.read_text(encoding="utf-8")
    text = text.replace(
        'simulation) echo "mode=simulation-multi url=http://$NODE_IP:30001" ;;',
        'simulation) echo "mode=simulation-multi entry=HybriSim-Bridge" ;;',
    )
    text = text.replace(
        '    echo "mode=simulation-multi url=http://$NODE_IP:30001"',
        '    echo "mode=simulation-multi entry=HybriSim-Bridge"',
    )
    multi_script.write_text(text, encoding="utf-8", newline="\n")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("application", choices=("sock-shop", "train-ticket"))
    parser.add_argument("repository", type=Path)
    args = parser.parse_args()
    root = args.repository.resolve()
    if not (root / ".git").exists():
        raise SystemExit(f"not a Git worktree: {root}")
    if args.application == "sock-shop":
        migrate_sock_shop(root)
    else:
        migrate_train_ticket(root)


if __name__ == "__main__":
    main()
