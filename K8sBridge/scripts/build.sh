#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
target="${GOOS:-linux}"
arch="${GOARCH:-amd64}"
output="$root/bin/$target-$arch"
mkdir -p "$output"

cd "$root"
CGO_ENABLED=0 GOOS="$target" GOARCH="$arch" \
  go build -trimpath -ldflags='-s -w' \
  -o "$output/hybrisim-k8s-bridge" ./cmd/hybrisim-k8s-bridge
