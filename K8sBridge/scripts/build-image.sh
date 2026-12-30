#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image="${1:-hybrisim-k8s-bridge:dev}"

"$root/scripts/build.sh" linux amd64
docker build --build-arg TARGETARCH=amd64 -t "$image" "$root"
