# Kubernetes: architecture and the control loop

For backend SDE2/SDE3 roles, Kubernetes questions are about running services well on it: how a deployment actually rolls out, why a pod was killed, how traffic reaches a pod, and how autoscaling reacts. You are not expected to be a platform engineer, but you are expected to debug your own service.

:::tip The one idea behind everything
Kubernetes is a set of **controllers reconciling desired state** (objects stored in etcd via the API server) **with actual state**. Every behaviour, from rollouts to self-healing, is some controller noticing a difference and acting. Say this early in any Kubernetes answer.
:::

## Components

```mermaid
flowchart LR
  subgraph CP[Control plane]
    API[kube-apiserver] --- ETCD[(etcd)]
    SCH[kube-scheduler] --> API
    CM[controller-manager] --> API
    CCM[cloud-controller-manager] --> API
  end
  subgraph N1[Worker node]
    KL[kubelet] --> CR[containerd]
    KP[kube-proxy or eBPF dataplane]
    P1[Pods]
  end
  KL --> API
  KP --> API
  U[kubectl / CI] --> API
```

| Component | Role |
|---|---|
| **API server** | The only component that talks to etcd. Authn, authz (RBAC), admission (validating and mutating webhooks), then persist. Everything else watches it |
| **etcd** | Raft-replicated key-value store of all cluster state. Quorum of 3 or 5 |
| **Scheduler** | Picks a node for each unscheduled pod: filter (resources, taints, affinity) then score (spread, balance) |
| **Controller manager** | Built-in controllers: Deployment, ReplicaSet, Job, Node, EndpointSlice, and more |
| **kubelet** | On each node: makes the pods assigned to it run, runs probes, reports status |
| **kube-proxy / CNI** | Service virtual IPs to pod IPs (iptables, IPVS or eBPF with Cilium); CNI plugin gives each pod an IP |

## What happens on `kubectl apply -f deployment.yaml`

```mermaid
sequenceDiagram
  participant U as kubectl
  participant A as API server
  participant D as Deployment controller
  participant R as ReplicaSet controller
  participant S as Scheduler
  participant K as kubelet
  U->>A: apply Deployment (desired replicas 3)
  A->>A: authn, RBAC, admission, store in etcd
  D->>A: watch: new template, create ReplicaSet
  R->>A: watch: create 3 Pods (no node yet)
  S->>A: watch: bind each Pod to a node
  K->>A: watch: Pod bound to me
  K->>K: pull image, start containers, run probes
  K->>A: Pod Ready
```

No component calls another directly; they all **watch** the API server and write back. That is why the system tolerates restarts of any controller.

## Core objects you must know

| Object | Purpose |
|---|---|
| Pod | One or more containers sharing network namespace and volumes; the unit of scheduling |
| Deployment → ReplicaSet | Stateless replicas with rolling updates and rollback |
| StatefulSet | Stable identity (`db-0`, `db-1`), ordered rollout, per-pod persistent volumes |
| DaemonSet | One pod per node (log agents, CNI, node exporters) |
| Job / CronJob | Run to completion; retries with `backoffLimit` |
| Service | Stable virtual IP and DNS name in front of a set of pods (selected by labels) |
| Ingress / Gateway API | HTTP routing from outside into Services |
| ConfigMap / Secret | Configuration and credentials (Secrets are only base64 unless encryption at rest is enabled) |
| PersistentVolumeClaim | A request for storage, bound to a PersistentVolume via a StorageClass |
| Namespace | Scope for names, quotas, RBAC and network policies |

## Scheduling controls

- **Requests** decide placement (the scheduler sums requests, not actual usage). **Limits** cap usage at runtime.
- **Node selectors and affinity** (must or prefer certain nodes), **pod anti-affinity** and **topology spread constraints** (spread replicas across zones and nodes so one failure does not take all of them).
- **Taints and tolerations** keep pods off nodes unless they opt in (GPU nodes, dedicated pools).
- **Priority classes and preemption**: critical pods can evict lower-priority ones when the cluster is full.

## Quick check

:::q[mid] What actually happens when a node dies?
The node controller stops receiving kubelet heartbeats (node leases), marks the node `NotReady`, and after a timeout taints it; pods on it are evicted (default toleration about 5 minutes). Their ReplicaSets see fewer running pods and create replacements that the scheduler places elsewhere. EndpointSlices drop the dead pods so Services stop routing to them. StatefulSet pods are not replaced automatically until the old pod is confirmed gone, to avoid two pods with the same identity.
:::

:::q[senior] Why does Kubernetes use level-triggered reconciliation rather than events?
Events can be missed (controller restart, network blip). A level-triggered controller compares the full desired state with the full actual state every time it runs, so it converges no matter which events were lost. It also makes controllers idempotent and restartable. The same principle applies to your own systems: prefer reconciliation loops over relying on every event arriving exactly once.
:::
