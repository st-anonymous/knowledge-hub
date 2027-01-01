# Kubernetes: running a service well

This page is the practical core: probes, resources, rollouts, autoscaling and how traffic reaches your pods. Most interview scenarios ("pods restart in a loop", "latency spikes during deploys", "we got OOMKilled") are answered here.

## Probes

| Probe | Failure means | Typical mistake |
|---|---|---|
| **Startup** | Still starting; other probes wait | Missing for slow-starting JVM apps, so liveness kills them during boot |
| **Readiness** | Remove the pod from Service endpoints, keep it running | Checking downstream dependencies: one slow database makes every pod unready and causes a full outage |
| **Liveness** | Restart the container | Same endpoint as readiness, or too aggressive timeouts, so a GC pause causes restarts and a crash loop |

:::warn Rule of thumb
Liveness checks only "is this process wedged" (cheap, local). Readiness checks "can I serve traffic now" (warmed up, not draining), but not deep dependencies. Use a startup probe for the JVM's slow start.
:::

## Resources and QoS

| QoS class | Set when | Eviction order under node memory pressure |
|---|---|---|
| Guaranteed | Requests = limits for CPU and memory in every container | Last |
| Burstable | Some requests set | Middle |
| BestEffort | Nothing set | First |

- **Memory limit exceeded → OOMKilled** (exit code 137). Memory is not compressible.
- **CPU limit exceeded → throttled** (CFS quota), not killed. Throttling shows up as latency spikes. Many teams set CPU requests but no CPU limits for latency-sensitive services.
- **JVM in containers:** size the heap from the container limit (`MaxRAMPercentage`), leave room for non-heap memory. See [JVM memory](#java-jvm-page).

## Rollouts

```yaml
strategy:
  type: RollingUpdate
  rollingUpdate:
    maxSurge: 25%        # extra pods allowed during rollout
    maxUnavailable: 0    # never drop below desired capacity
```

Zero-downtime checklist:
1. Readiness probe gates traffic to new pods.
2. **Graceful shutdown:** on SIGTERM, stop accepting new work, finish in-flight requests, then exit within `terminationGracePeriodSeconds` (default 30 s). Spring Boot: `server.shutdown=graceful` (the default since 3.4).
3. A short `preStop` sleep (5–10 s) so endpoint removal propagates to load balancers and kube-proxy before the app stops listening.
4. **PodDisruptionBudget** so node drains do not take too many replicas at once.
5. Backward-compatible changes (API and database) because old and new versions run together.

Canary and blue/green are done with two Deployments behind weighted routing (Gateway API, service mesh, or Argo Rollouts / Flagger with automated metric analysis).

## Autoscaling

| Scaler | Scales | Signal |
|---|---|---|
| **HPA** | Replica count | CPU or memory utilisation relative to **requests**, custom metrics (RPS, queue lag). Since 1.37 `minReplicas: 0` works by default (beta), but only with an object or external metric, because zero pods report no CPU |
| **KEDA** | Replicas, including to zero | Event sources: Kafka lag, SQS depth, cron |
| **VPA** | Requests and limits | Historical usage (recommendation mode is safest). In-place pod resize, stable since 1.35, changes CPU and memory without recreating the pod; a JVM still keeps the heap size it started with |
| **Cluster Autoscaler / Karpenter** | Nodes | Pending pods that cannot be scheduled |

HPA reacts in tens of seconds; new nodes take minutes. For spiky traffic keep headroom (lower target utilisation), use scheduled scaling before known peaks, and scale on a leading signal (queue lag, RPS) rather than CPU.

## Networking

```mermaid
flowchart LR
  C[Client] --> LB[Cloud load balancer]
  LB --> GW[Ingress controller or Gateway]
  GW -->|route by host and path| SVC[Service: ClusterIP]
  SVC --> P1[Pod]
  SVC --> P2[Pod]
  P1 -->|"orders.default.svc.cluster.local"| SVC2[Another Service]
```

- Every pod gets its own IP; pods talk directly without NAT (the CNI makes this work).
- **Service types:** `ClusterIP` (internal VIP), `NodePort`, `LoadBalancer` (cloud LB), headless (`clusterIP: None`, DNS returns pod IPs; used by StatefulSets and client-side load balancing).
- **kube-proxy** load-balances connections, not requests. Long-lived HTTP/2 or gRPC connections stick to one pod, causing imbalance: use a mesh or client-side load balancing for gRPC.
- **Ingress** is the older HTTP routing API; **Gateway API** is its successor with roles (infrastructure vs app teams), traffic splitting and more protocols. The community ingress-nginx controller has been retired, which pushes new setups to Gateway API implementations.
- **NetworkPolicy** is default-allow until you add policies; start with default-deny per namespace and allow what is needed.

## Config and secrets

ConfigMaps and Secrets as env vars are read once at start; as mounted files they update in place (the app must reload). Store real secrets in a manager (Vault, AWS Secrets Manager) synced by External Secrets Operator or a CSI driver; enable etcd encryption at rest.

## Quick check

:::q[mid] A pod is in CrashLoopBackOff. How do you debug it?
`kubectl describe pod` (events: image pull, OOMKilled, probe failures), `kubectl logs --previous` for the crashed container's output, check exit code (137 = killed, often OOM; 1 = app error), compare liveness timing with startup time, and check config or secrets the app needs at boot. Run the image locally with the same env if needed.
:::

:::q[mid] Why do requests fail for a few seconds during every rolling deploy?
Usually the old pods stop before load balancers stop sending traffic (no `preStop` delay, no graceful shutdown), or new pods receive traffic before they are ready (readiness probe passes too early, before warm-up). Fix with readiness that reflects real readiness, `preStop` sleep, graceful shutdown, and `maxUnavailable: 0`.
:::

:::q[senior] Your service's p99 jumps every few minutes, CPU usage is only 40% of the limit. What do you suspect?
CPU throttling: the CFS quota is enforced per 100 ms period, so a multi-threaded JVM (GC threads, JIT, request threads) can burn the quota in 20 ms and be paused for 80 ms, even with low average usage. Check `container_cpu_cfs_throttled_periods_total`. Fix by removing or raising CPU limits, setting `-XX:ActiveProcessorCount` appropriately, and sizing thread pools to the CPU request.
:::
