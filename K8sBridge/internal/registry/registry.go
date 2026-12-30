package registry

import (
	"bufio"
	"context"
	"crypto/sha256"
	"crypto/tls"
	"crypto/x509"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/url"
	"os"
	"sort"
	"strings"
	"sync"
	"time"

	"hybrisim/k8sbridge/internal/protocol"
)

type SourceIdentity struct {
	TargetID       uint32
	Service        string
	PodUID         string
	PodIP          string
	LogicalReplica uint32
}

type Snapshot struct {
	Targets      map[uint32]protocol.TargetSnapshot
	Definitions  map[uint32]protocol.TargetDefinition
	SourceByIP   map[string]SourceIdentity
	Digest       string
	ResourceByNS map[string]string
}

type Resolver interface {
	Resolve(context.Context, []protocol.TargetDefinition) (Snapshot, error)
	Watch(context.Context, Snapshot, func(error))
}

type KubernetesResolver struct {
	api    string
	token  string
	client *http.Client
}

func NewKubernetesResolver(api, tokenFile, caFile string) (*KubernetesResolver, error) {
	token, err := os.ReadFile(tokenFile)
	if err != nil {
		return nil, fmt.Errorf("read Kubernetes service-account token: %w", err)
	}
	ca, err := os.ReadFile(caFile)
	if err != nil {
		return nil, fmt.Errorf("read Kubernetes service-account CA: %w", err)
	}
	pool := x509.NewCertPool()
	if !pool.AppendCertsFromPEM(ca) {
		return nil, fmt.Errorf("Kubernetes service-account CA contains no certificates")
	}
	transport := &http.Transport{
		Proxy:           http.ProxyFromEnvironment,
		DialContext:     (&net.Dialer{Timeout: 5 * time.Second, KeepAlive: 30 * time.Second}).DialContext,
		TLSClientConfig: &tls.Config{MinVersion: tls.VersionTLS12, RootCAs: pool},
		MaxIdleConns:    32,
		IdleConnTimeout: 90 * time.Second,
	}
	return &KubernetesResolver{
		api: strings.TrimRight(api, "/"), token: strings.TrimSpace(string(token)),
		client: &http.Client{Transport: transport, Timeout: 15 * time.Second},
	}, nil
}

func (r *KubernetesResolver) Resolve(ctx context.Context,
	targets []protocol.TargetDefinition) (Snapshot, error) {
	result := Snapshot{
		Targets:      make(map[uint32]protocol.TargetSnapshot),
		Definitions:  make(map[uint32]protocol.TargetDefinition),
		SourceByIP:   make(map[string]SourceIdentity),
		ResourceByNS: make(map[string]string),
	}
	byNamespace := make(map[string][]protocol.TargetDefinition)
	for _, target := range targets {
		if target.ID == 0 || target.Namespace == "" || target.Service == "" ||
			target.PortName == "" || target.ExpectedReplicas == 0 {
			return Snapshot{}, fmt.Errorf("invalid target definition: %+v", target)
		}
		if _, exists := result.Definitions[target.ID]; exists {
			return Snapshot{}, fmt.Errorf("duplicate target id %d", target.ID)
		}
		result.Definitions[target.ID] = target
		byNamespace[target.Namespace] = append(byNamespace[target.Namespace], target)
	}

	for namespace, namespaceTargets := range byNamespace {
		list, err := r.listNamespace(ctx, namespace)
		if err != nil {
			return Snapshot{}, err
		}
		result.ResourceByNS[namespace] = list.Metadata.ResourceVersion
		for _, target := range namespaceTargets {
			snapshot, err := buildTargetSnapshot(target, list.Items)
			if err != nil {
				return Snapshot{}, err
			}
			result.Targets[target.ID] = snapshot
			for index, endpoint := range snapshot.Endpoints {
				if _, exists := result.SourceByIP[endpoint.PodIP]; exists {
					return Snapshot{}, fmt.Errorf("Pod IP %s belongs to more than one registered target", endpoint.PodIP)
				}
				result.SourceByIP[endpoint.PodIP] = SourceIdentity{
					TargetID: target.ID, Service: target.Service, PodUID: endpoint.PodUID,
					PodIP: endpoint.PodIP, LogicalReplica: uint32(index + 1),
				}
			}
		}
	}
	result.Digest = snapshotDigest(result.Targets)
	return result, nil
}

func (r *KubernetesResolver) Watch(ctx context.Context, initial Snapshot, invalidated func(error)) {
	var once sync.Once
	for namespace, resourceVersion := range initial.ResourceByNS {
		namespace := namespace
		resourceVersion := resourceVersion
		services := make(map[string]struct{})
		for _, definition := range initial.Definitions {
			if definition.Namespace == namespace {
				services[definition.Service] = struct{}{}
			}
		}
		go func() {
			for ctx.Err() == nil {
				nextVersion, changed, err := r.watchNamespace(ctx, namespace, resourceVersion, services)
				if ctx.Err() != nil {
					return
				}
				if err != nil {
					once.Do(func() { invalidated(err) })
					return
				}
				resourceVersion = nextVersion
				if changed {
					once.Do(func() {
						invalidated(fmt.Errorf("registered EndpointSlice topology changed in namespace %s", namespace))
					})
					return
				}
			}
		}()
	}
}

func (r *KubernetesResolver) listNamespace(ctx context.Context, namespace string) (endpointSliceList, error) {
	path := fmt.Sprintf("%s/apis/discovery.k8s.io/v1/namespaces/%s/endpointslices",
		r.api, url.PathEscape(namespace))
	request, err := http.NewRequestWithContext(ctx, http.MethodGet, path, nil)
	if err != nil {
		return endpointSliceList{}, err
	}
	r.authorize(request)
	response, err := r.client.Do(request)
	if err != nil {
		return endpointSliceList{}, fmt.Errorf("list EndpointSlices in %s: %w", namespace, err)
	}
	defer response.Body.Close()
	if response.StatusCode != http.StatusOK {
		body, _ := io.ReadAll(io.LimitReader(response.Body, 4096))
		return endpointSliceList{}, fmt.Errorf("list EndpointSlices in %s: HTTP %d: %s",
			namespace, response.StatusCode, strings.TrimSpace(string(body)))
	}
	var list endpointSliceList
	if err := json.NewDecoder(io.LimitReader(response.Body, 32<<20)).Decode(&list); err != nil {
		return endpointSliceList{}, fmt.Errorf("decode EndpointSlices in %s: %w", namespace, err)
	}
	return list, nil
}

func (r *KubernetesResolver) watchNamespace(ctx context.Context, namespace, resourceVersion string,
	services map[string]struct{}) (string, bool, error) {
	values := url.Values{}
	values.Set("watch", "1")
	values.Set("allowWatchBookmarks", "true")
	values.Set("timeoutSeconds", "300")
	if resourceVersion != "" {
		values.Set("resourceVersion", resourceVersion)
	}
	path := fmt.Sprintf("%s/apis/discovery.k8s.io/v1/namespaces/%s/endpointslices?%s",
		r.api, url.PathEscape(namespace), values.Encode())
	request, err := http.NewRequestWithContext(ctx, http.MethodGet, path, nil)
	if err != nil {
		return resourceVersion, false, err
	}
	r.authorize(request)
	client := *r.client
	client.Timeout = 0
	response, err := client.Do(request)
	if err != nil {
		return resourceVersion, false, fmt.Errorf("watch EndpointSlices in %s: %w", namespace, err)
	}
	defer response.Body.Close()
	if response.StatusCode != http.StatusOK {
		return resourceVersion, false, fmt.Errorf("watch EndpointSlices in %s: HTTP %d", namespace, response.StatusCode)
	}

	reader := bufio.NewReader(response.Body)
	decoder := json.NewDecoder(reader)
	for {
		var event watchEvent
		if err := decoder.Decode(&event); err != nil {
			if ctx.Err() != nil {
				return resourceVersion, false, ctx.Err()
			}
			if errors.Is(err, io.EOF) {
				return resourceVersion, false, nil
			}
			return resourceVersion, false, fmt.Errorf("watch EndpointSlices in %s ended: %w", namespace, err)
		}
		var metadataOnly struct {
			Metadata objectMeta `json:"metadata"`
		}
		if err := json.Unmarshal(event.Object, &metadataOnly); err != nil {
			return resourceVersion, false, fmt.Errorf("decode EndpointSlice watch metadata in %s: %w", namespace, err)
		}
		if metadataOnly.Metadata.ResourceVersion != "" {
			resourceVersion = metadataOnly.Metadata.ResourceVersion
		}
		if event.Type == "BOOKMARK" {
			continue
		}
		if event.Type == "ERROR" {
			return resourceVersion, false, fmt.Errorf("EndpointSlice watch in %s returned ERROR", namespace)
		}
		service := metadataOnly.Metadata.Labels["kubernetes.io/service-name"]
		if _, registered := services[service]; registered {
			return resourceVersion, true, nil
		}
	}
}

func (r *KubernetesResolver) authorize(request *http.Request) {
	request.Header.Set("Authorization", "Bearer "+r.token)
	request.Header.Set("Accept", "application/json")
}

func buildTargetSnapshot(target protocol.TargetDefinition,
	slices []endpointSlice) (protocol.TargetSnapshot, error) {
	endpoints := make([]protocol.Endpoint, 0, target.ExpectedReplicas)
	for _, slice := range slices {
		if slice.Metadata.Labels["kubernetes.io/service-name"] != target.Service {
			continue
		}
		port := int32(0)
		for _, candidate := range slice.Ports {
			if candidate.Name != nil && *candidate.Name == target.PortName && candidate.Port != nil {
				port = *candidate.Port
				break
			}
		}
		if port < 1 || port > 65535 {
			continue
		}
		for _, endpoint := range slice.Endpoints {
			if endpoint.Conditions.Ready != nil && !*endpoint.Conditions.Ready {
				continue
			}
			if endpoint.TargetRef == nil || endpoint.TargetRef.Kind != "Pod" ||
				endpoint.TargetRef.UID == "" || endpoint.TargetRef.Name == "" {
				continue
			}
			for _, address := range endpoint.Addresses {
				if net.ParseIP(address) == nil {
					continue
				}
				node := ""
				if endpoint.NodeName != nil {
					node = *endpoint.NodeName
				}
				endpoints = append(endpoints, protocol.Endpoint{
					PodUID: endpoint.TargetRef.UID, PodName: endpoint.TargetRef.Name,
					PodIP: address, Port: uint32(port), Node: node,
				})
			}
		}
	}
	sort.Slice(endpoints, func(i, j int) bool {
		if endpoints[i].PodName != endpoints[j].PodName {
			return endpoints[i].PodName < endpoints[j].PodName
		}
		return endpoints[i].PodUID < endpoints[j].PodUID
	})
	if len(endpoints) != int(target.ExpectedReplicas) {
		return protocol.TargetSnapshot{}, fmt.Errorf(
			"target %s/%s port %s requires exactly %d ready Pod endpoints; found %d",
			target.Namespace, target.Service, target.PortName, target.ExpectedReplicas, len(endpoints))
	}
	digest := sha256.New()
	for _, endpoint := range endpoints {
		fmt.Fprintf(digest, "%s\x00%s\x00%s\x00%d\x00", endpoint.PodUID, endpoint.PodName,
			endpoint.PodIP, endpoint.Port)
	}
	sum := digest.Sum(nil)
	return protocol.TargetSnapshot{
		TargetID: target.ID, BindingGeneration: binary.BigEndian.Uint64(sum[:8]), Endpoints: endpoints,
	}, nil
}

func snapshotDigest(targets map[uint32]protocol.TargetSnapshot) string {
	ids := make([]int, 0, len(targets))
	for id := range targets {
		ids = append(ids, int(id))
	}
	sort.Ints(ids)
	hash := sha256.New()
	for _, id := range ids {
		snapshot := targets[uint32(id)]
		fmt.Fprintf(hash, "%d:%d;", snapshot.TargetID, snapshot.BindingGeneration)
	}
	return fmt.Sprintf("sha256:%x", hash.Sum(nil))
}

type objectMeta struct {
	ResourceVersion string            `json:"resourceVersion"`
	Labels          map[string]string `json:"labels"`
}

type endpointSliceList struct {
	Metadata objectMeta      `json:"metadata"`
	Items    []endpointSlice `json:"items"`
}

type endpointSlice struct {
	Metadata  objectMeta           `json:"metadata"`
	Ports     []endpointSlicePort  `json:"ports"`
	Endpoints []endpointSliceEntry `json:"endpoints"`
}

type endpointSlicePort struct {
	Name *string `json:"name"`
	Port *int32  `json:"port"`
}

type endpointSliceEntry struct {
	Addresses  []string `json:"addresses"`
	Conditions struct {
		Ready *bool `json:"ready"`
	} `json:"conditions"`
	TargetRef *struct {
		Kind string `json:"kind"`
		Name string `json:"name"`
		UID  string `json:"uid"`
	} `json:"targetRef"`
	NodeName *string `json:"nodeName"`
}

type watchEvent struct {
	Type   string          `json:"type"`
	Object json.RawMessage `json:"object"`
}
