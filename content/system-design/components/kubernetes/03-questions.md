# Kubernetes: interview question bank

Pages: [Architecture](#k8s-architecture), [Running a service](#k8s-workloads).

:::q[basic] Deployment vs StatefulSet?
Deployment: interchangeable replicas, random names, shared or no storage, parallel rollout. StatefulSet: stable names and DNS (`kafka-0`), stable per-pod volumes that follow the identity, ordered start and rollout. Use StatefulSets for databases, Kafka, ZooKeeper-like systems, but prefer managed services or operators for those in production.
:::

:::q[basic] What is a Service and how does it find pods?
A stable virtual IP and DNS name. Its label selector defines the pods; the EndpointSlice controller keeps the list of ready pod IPs; kube-proxy (or an eBPF dataplane) programs each node to forward the VIP to one of them.
:::

:::q[mid] Requests vs limits, and what happens when each is exceeded?
Requests are what the scheduler reserves and what HPA percentages are relative to. Limits are enforced at runtime: memory over limit → container is OOMKilled; CPU over limit → throttled. Pods using more memory than requested are first in line for eviction when the node is under pressure.
:::

:::q[mid] How do you run a database migration safely in Kubernetes?
As a separate Job (or an init step in the CD pipeline) run once before the new version rolls out, not in every pod's startup (multiple pods would race). Migrations must be backward compatible with the old version (expand and contract), because both versions run during the rollout. Use a migration lock (Flyway and Liquibase take one).
:::

:::q[mid] How do you keep replicas from all landing in one zone?
Topology spread constraints with `topologyKey: topology.kubernetes.io/zone` and `maxSkew: 1`, or pod anti-affinity. Plus a PodDisruptionBudget so drains keep enough replicas running.
:::

:::q[senior] Design multi-tenant isolation on a shared cluster.
Namespace per tenant or team with RBAC, ResourceQuotas and LimitRanges; default-deny NetworkPolicies; Pod Security Admission at `restricted`; separate node pools with taints for noisy or sensitive tenants; per-tenant secrets with an external secret store. For hostile multi-tenancy (untrusted code), namespaces are not enough: use separate clusters or sandboxed runtimes (gVisor, Kata) and virtual clusters.
:::

:::q[senior] HPA is scaling on CPU but the service still falls over during traffic spikes. Why, and what do you change?
CPU lags the real signal, metrics are scraped every 15–30 s, scale-up has stabilisation windows, new pods need JVM warm-up, and new nodes take minutes. Change: scale on a leading metric (RPS or queue lag via KEDA/custom metrics), lower the target utilisation for headroom, set aggressive scale-up behaviour and slow scale-down, keep a buffer of warm nodes (overprovisioning pods with low priority), and add load shedding or rate limiting so overload degrades gracefully.
:::

:::q[senior] When would you not use Kubernetes?
Small teams with a few services (a PaaS or serverless like Cloud Run, ECS or Lambda gives most benefits with less operational load), latency-critical systems that need bare-metal tuning, or stateful systems where a managed database is better than running your own operator. Kubernetes pays off with many services, many teams, and a platform team to own it.
:::
