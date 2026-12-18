# Payment system

Payments are where correctness beats everything: **never charge twice, never lose money, always be able to explain every cent**. The design centres on idempotency, a state machine per payment, a double-entry ledger, integration with external payment service providers (PSPs), and reconciliation.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Charge a customer for an order (cards, UPI, wallets) via PSPs | Exactly-once effect for charges and refunds |
| Refunds (full and partial) | Strong consistency for balances and ledger |
| Payouts to merchants or sellers | Auditability: every change traceable |
| Status queries and webhooks to merchants | Availability 99.99%; PSP failures tolerated |
| Reconciliation with PSP settlement reports | PCI DSS: card data never touches our servers |

## 2. Estimates

- 10M payments/day ≈ 115/s average, peaks 2k/s (sales). Throughput is modest; **correctness and latency to PSPs** dominate.
- Ledger entries: ~4 per payment (debits and credits) → 40M rows/day.

## 3. High-level design

```mermaid
flowchart LR
  CL[Checkout client] -->|card data tokenised in PSP's hosted fields| PSP[(PSP: Stripe, Adyen, Razorpay)]
  CL --> API[Payment API: idempotency key]
  API --> PS[Payment service: state machine]
  PS --> DB[(Payments DB: payments, attempts, idempotency)]
  PS -->|authorise, capture, refund| PSPA[PSP adapters with circuit breakers]
  PSPA --> PSP
  PSP -.webhooks.-> WH[Webhook handler: verify signature, dedupe]
  WH --> PS
  PS -->|outbox events| K[Kafka]
  K --> LED[Ledger service: double-entry]
  LED --> LDB[(Ledger DB: append-only)]
  REC[Reconciliation jobs] --> LDB
  PSP -.settlement files.-> REC
```

## 4. Deep dives

### Idempotency end to end

1. The client generates an **idempotency key** per payment intent; the API stores it with a unique constraint and the request hash. Retries return the same result.
2. The payment service calls the PSP with **its own idempotency key** (payment attempt id), so a timeout-then-retry does not create a second charge at the PSP.
3. Webhooks are deduplicated by the PSP's event id.
4. Ledger postings are keyed by (payment id, posting type) so replays do not double-post.

### Payment state machine

```mermaid
stateDiagram-v2
  [*] --> CREATED
  CREATED --> AUTHORIZING: submit to PSP
  AUTHORIZING --> AUTHORIZED: PSP approves
  AUTHORIZING --> FAILED: declined
  AUTHORIZING --> UNKNOWN: timeout
  UNKNOWN --> AUTHORIZED: status query or webhook
  UNKNOWN --> FAILED: status query or webhook
  AUTHORIZED --> CAPTURED: capture (order shipped)
  AUTHORIZED --> VOIDED: cancel before capture
  CAPTURED --> REFUNDED: refund
  CAPTURED --> PARTIALLY_REFUNDED: partial refund
```

The key insight: a **timeout is not a failure**. The payment goes to `UNKNOWN`, and a resolver queries the PSP (or waits for the webhook) before deciding. Retrying blindly or reporting failure to the user both risk double charges or lost money. Transitions are guarded (`UPDATE ... WHERE state = 'AUTHORIZING'`) so concurrent webhook and poller updates cannot conflict.

### Double-entry ledger

Every money movement is recorded as balanced entries: total debits = total credits.

| Event | Debit | Credit |
|---|---|---|
| Customer pays ₹1,000 | PSP receivable 1,000 | Merchant payable 970, Platform fee revenue 30 |
| PSP settles | Bank 1,000 | PSP receivable 1,000 |
| Payout to merchant | Merchant payable 970 | Bank 970 |

- **Append-only:** corrections are new reversing entries, never updates.
- Balances are derived (sum of entries), possibly cached in balance rows updated in the same transaction.
- Amounts in **minor units** as integers with explicit currency ([expense sharing](#lld-splitwise) uses the same rule).
- Invariants are checked continuously: every transaction balances; account balances match the sum of entries.

### Reconciliation

Daily jobs compare internal records with PSP settlement reports and bank statements: every captured payment appears in settlement with the expected amount and fee, and nothing unexpected appears. Mismatches create cases for operations. This is how you find lost webhooks, fee changes and bugs.

### PSP integration and routing

Adapters per PSP behind one interface; circuit breakers; routing rules (cost, success rate per card network, method, currency); failover to a secondary PSP for new attempts (never for an attempt in UNKNOWN state). Tokenisation keeps raw card data out of your systems (reduces PCI scope to SAQ A or A-EP).

### Consistency between services

Order service ↔ payment service via events and the outbox; a payment saga with compensation (void or refund) if the order cannot be fulfilled ([microservices](#spring-micro-page)). Use a relational database with serialisable or carefully locked transactions for the ledger; this is not the place for eventual consistency.

## 5. Failures and wrap-up

| Failure | Handling |
|---|---|
| PSP timeout | `UNKNOWN` state, resolve by query or webhook; never auto-retry the same charge with a new key |
| Webhook lost | Poll pending payments; reconciliation catches the rest |
| Duplicate submit from client | Idempotency key returns the first result |
| Ledger service down | Events wait in Kafka; payments still complete; ledger catches up in order |

## Follow-up questions

:::q[mid] Why authorise and capture separately?
Authorisation reserves funds when the order is placed; capture takes them when goods ship. If the order is cancelled before shipping, void the authorisation (no refund fees, nothing appears on the statement). Authorisations expire (often 7 days), so long delays need re-authorisation.
:::

:::q[senior] The user clicked pay, your server timed out calling the PSP, and the user clicks pay again. Walk through it.
The first attempt is in `UNKNOWN`. The second request arrives with the same idempotency key (the client reuses it for the same intent), so the API returns "processing" rather than creating a new attempt. A resolver queries the PSP using the first attempt's idempotency key: if it succeeded, the payment becomes AUTHORIZED and both requests see success; if it failed, a new attempt may be allowed. If the client generated a new key, the payment service still sees an existing in-flight attempt for the same order and blocks a second charge (one active payment per order, enforced by a unique constraint).
:::

:::q[senior] How do you prove the ledger is correct?
Invariants checked by jobs and constraints: every journal entry's debits equal credits (enforced at write), the sum over all accounts is zero, each account's cached balance equals the sum of its entries, every payment in CAPTURED has the expected postings, and daily reconciliation with external statements matches. Immutable entries plus these checks make errors detectable and explainable.
:::
