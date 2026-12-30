#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
application="${1:?usage: deploy.sh sock-shop|train-ticket TOKEN_FILE [IMAGE]}"
token_file="${2:?usage: deploy.sh sock-shop|train-ticket TOKEN_FILE [IMAGE]}"
image="${3:-hybrisim-k8s-bridge:dev}"
overlay="$root/deploy/overlays/$application"

test -f "$overlay/kustomization.yaml"

test -s "$token_file"
if [[ "$(wc -c < "$token_file")" -lt 32 ]]; then
  echo "bridge token must contain at least 32 bytes" >&2
  exit 1
fi

kubectl create namespace hybrisim-bridge --dry-run=client -o yaml | kubectl apply -f -
if [[ "$application" == "sock-shop" ]]; then
  kubectl create namespace sock-shop --dry-run=client -o yaml | kubectl apply -f -
fi
kubectl -n hybrisim-bridge create secret generic hybrisim-bridge-auth \
  --from-file=token="$token_file" --dry-run=client -o yaml | kubectl apply -f -
kubectl kustomize "$overlay" | \
  sed "s|image: hybrisim-k8s-bridge:dev|image: $image|" | kubectl apply -f -
kubectl -n hybrisim-bridge rollout status deployment/hybrisim-k8s-bridge --timeout=120s
