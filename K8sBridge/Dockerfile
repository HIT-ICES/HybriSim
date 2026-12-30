FROM scratch
ARG TARGETARCH=amd64
COPY bin/linux-${TARGETARCH}/hybrisim-k8s-bridge /hybrisim-k8s-bridge
USER 65532:65532
ENTRYPOINT ["/hybrisim-k8s-bridge"]
