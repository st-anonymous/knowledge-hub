# Parking lot: follow-up questions

What interviewers push on after the base design, with model answers. The best answers name the change, the class it touches, and why the rest of the design does not move.

## Extensibility

:::q[basic] Add a new vehicle type: a van that needs a large spot.
Add `VAN` to `VehicleType` and one entry in the fit table (`VAN -> [LARGE]`), plus a rate in the pricing config. No new classes and no changes to allocation, because the allocator reads the fit table. This is the payoff of keeping fit rules as data.
:::

:::q[mid] Add EV charging that is billed per kWh on top of parking.
Model the charger as part of the EV spot (or a `ChargingPoint` attached to it) that records a `ChargingSession` with energy used. Pricing becomes a composition: `HourlyPricing` plus an `EvChargingFee` decorator that reads the session from the ticket. Allocation already prefers EV spots for electric cars; make sure non-EVs only take EV spots as a last resort, or never, by policy.
:::

:::q[mid] Support monthly passes.
A `Pass` entity (holder, plate numbers, validity, lot). At entry, if the plate has a valid pass, still issue a ticket (for occupancy tracking) but with a `PassPricing` that returns zero, chosen by a pricing resolver. Optionally reserve a quota of spots for pass holders.
:::

:::q[mid] Add reservations through an app.
New spot state RESERVED with an expiry, a `Reservation` entity (user, lot, spot type, window), and an allocator rule that honours it: at arrival the reserved spot is converted to a ticket. A scheduler releases expired reservations. Overbooking policy and no-show fees are business decisions to ask about.
:::

:::q[mid] Change the allocation rule to "spread cars evenly across floors".
Write a new `SpotAllocationStrategy` that picks the floor with the most free spots of the allowed type (floors already track counts in O(1)) and inject it. Nothing else changes.
:::

## Design choices

:::q[mid] Why is the fee computed at exit rather than stored at entry?
Duration is only known at exit, and rates may change during the stay. Store the inputs (entry time, vehicle type, applicable rate plan id if you need price locking) and compute at exit. If the business wants the entry-time rate honoured, store the plan id on the ticket.
:::

:::q[mid] How does the display board stay in sync?
Observer pattern: floors publish free-count changes, boards subscribe. In a distributed setup the same thing becomes events on a message bus that update an availability read model. Boards can be eventually consistent; allocation must not be.
:::

:::q[mid] What happens when the lot is full?
`allocate` returns empty and the entry gate shows "Full" without raising the barrier. Boards listening to free counts can show "Full" before cars even reach the gate. Optionally offer a waitlist or redirect to a nearby lot (an HLD extension).
:::

:::q[senior] How would you handle a lost ticket?
Look up the active ticket by plate number (index tickets by plate). If found, charge normally, otherwise charge a fixed lost-ticket fee (typically a full day). Mark the ticket LOST then PAID so the audit trail shows it. With plate recognition, the ticket becomes optional.
:::

:::q[senior] How would you test this design?
Unit tests per strategy (pricing edge cases: 0 minutes, exactly 60, 61; allocation preferences and full lot). Floor tests for take and release counts. A concurrency test that fires many parks at once and asserts no spot is assigned twice (the demo does this). With a DB, an integration test running parallel transactions against the `SKIP LOCKED` query. Use an injectable `Clock` so time-based pricing is deterministic.
:::

## Variants you may be asked instead

| Variant | What changes |
|---|---|
| Valet parking | Attendant assigns spots; add an `Attendant` and key tracking; allocation is manual or assisted |
| Airport long-stay | Pre-booking, shuttle, daily rates; reservations become central |
| Street parking with sensors | No gates; sensor events update spot status; payment by app per zone |
| Multi-lot city system | Becomes HLD: sharding by lot, availability search, see [Concurrency and scaling](#parking-concurrency) |
