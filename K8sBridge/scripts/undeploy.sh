#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
application="${1:?usage: undeploy.sh sock-shop|train-ticket}"
overlay="$root/deploy/overlays/$application"

kubectl -n hybrisim-bridge delete secret hybrisim-bridge-auth --ignore-not-found
kubectl delete --ignore-not-found -k "$overlay"
