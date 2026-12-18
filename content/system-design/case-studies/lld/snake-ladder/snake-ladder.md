# Snake and ladder

A common machine-coding prompt (60 to 90 minutes, runnable code). There is no hard algorithm; you are scored on a clean model, rules that are easy to change, input validation, and tests that do not depend on randomness. Clarify the rule variants first, because they change the code.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Board size? | Configurable (100 by default) |
| Players? | 2 or more, turns in order |
| Rolling a six? | Extra roll; three sixes in a row forfeit the turn |
| Overshooting the last square? | Configurable: need an exact roll, or clamp to the last square |
| Chained jumps (ladder lands on a snake head)? | Follow until a plain square; reject cycles at setup |
| Dice? | One fair die; pluggable for two dice or tests |
| Game ends? | When the first player reaches the last square |

## Model

```mermaid
classDiagram
  class Game {
    -Board board
    -Dice dice
    -Deque~Player~ turns
    -Map positions
    +playTurn() List~Move~
    +playToEnd(maxTurns) Player
  }
  class Board {
    +int size
    -Map jumps
    +resolve(pos) int
  }
  class Dice {
    <<interface>>
    +roll() int
  }
  class Jump {
    +int from
    +int to
  }
  class Player
  class Move
  Game --> Board
  Game --> Dice
  Game --> Player
  Game ..> Move
  Board --> Jump
```

```java
record Jump(int from, int to) {}                       // snake if to < from, ladder if to > from
record Player(String id, String name) {}
record Move(Player player, int roll, int from, int to, String note) {}

/** Dice are a strategy so tests can inject a fixed sequence and variants (two dice, crooked dice) plug in. */
interface Dice { int roll(); }
static Dice fair(Random rnd) { return () -> 1 + rnd.nextInt(6); }
static Dice scripted(int... rolls) {
    Iterator<Integer> it = Arrays.stream(rolls).iterator();
    return it::next;
}
```

:::tip Snakes and ladders are one concept
A snake and a ladder are both a jump from one square to another. Modelling them as one `Jump` (or one map from square to destination) removes duplicate code; the direction tells you which it is for display.
:::

## Board with validation

Validation is where seniors stand out: jumps cannot start on the first or last square, two jumps cannot share a start, and chains must not form a cycle (which would loop forever).

```java
static final class Board {
    final int size; private final Map<Integer, Integer> jumps = new HashMap<>();
    Board(int size, List<Jump> list) {
        this.size = size;
        for (Jump j : list) {
            if (j.from() <= 1 || j.from() >= size || j.to() < 1 || j.to() > size || j.from() == j.to())
                throw new IllegalArgumentException("bad jump " + j);
            if (jumps.containsKey(j.from())) throw new IllegalArgumentException("two jumps start at " + j.from());
            jumps.put(j.from(), j.to());
        }
        for (int start : jumps.keySet()) {                       // chains are allowed, cycles are not
            Set<Integer> seen = new HashSet<>(); int cur = start;
            while (jumps.containsKey(cur)) {
                if (!seen.add(cur)) throw new IllegalArgumentException("jump cycle at " + start);
                cur = jumps.get(cur);
            }
        }
    }
    /** Follow jumps until landing on a plain square (supports chained jumps). */
    int resolve(int pos) { while (jumps.containsKey(pos)) pos = jumps.get(pos); return pos; }
}
```

## Game loop

```java
enum Status { IN_PROGRESS, FINISHED }
static final class Game {
    private final Board board; private final Dice dice; private final Deque<Player> turns;
    private final Map<Player, Integer> position = new HashMap<>();
    private final List<Move> history = new ArrayList<>();
    private final boolean exactFinish; private final int maxConsecutiveSixes = 3;
    private Status status = Status.IN_PROGRESS; private Player winner;

    Game(Board board, Dice dice, List<Player> players, boolean exactFinish) {
        if (players.size() < 2) throw new IllegalArgumentException("need at least 2 players");
        this.board = board; this.dice = dice; this.turns = new ArrayDeque<>(players); this.exactFinish = exactFinish;
        players.forEach(p -> position.put(p, 0));
    }

    /** One turn: a six gives another roll; three sixes in a row forfeit the turn (back to where it started). */
    List<Move> playTurn() {
        if (status == Status.FINISHED) throw new IllegalStateException("game over");
        Player p = turns.pollFirst();
        int startOfTurn = position.get(p), sixes = 0; List<Move> moves = new ArrayList<>();
        while (true) {
            int roll = dice.roll(), from = position.get(p);
            if (roll == 6 && ++sixes == maxConsecutiveSixes) {
                position.put(p, startOfTurn);
                moves.add(new Move(p, roll, from, startOfTurn, "three sixes: turn forfeited"));
                break;
            }
            int target = from + roll; String note = "";
            if (target > board.size) {
                if (exactFinish) { target = from; note = "needs exact roll"; }
                else target = board.size;
            }
            int landed = board.resolve(target);
            if (landed != target) note = landed > target ? "ladder" : "snake";
            position.put(p, landed);
            moves.add(new Move(p, roll, from, landed, note));
            if (landed == board.size) { status = Status.FINISHED; winner = p; break; }
            if (roll != 6) break;
        }
        history.addAll(moves);
        if (status == Status.IN_PROGRESS) turns.addLast(p);
        return moves;
    }
    Player playToEnd(int maxTurns) {
        for (int i = 0; i < maxTurns && status == Status.IN_PROGRESS; i++) playTurn();
        return winner;
    }
    int position(Player p) { return position.get(p); }
    Status status() { return status; }
    List<Move> history() { return List.copyOf(history); }
}
```

## Testing without randomness

The dice is injected. A scripted dice makes every rule testable (ladder, bonus roll on six, exact finish, three sixes), and a seeded `Random` runs hundreds of full games to check invariants (positions stay in range, every game ends, the winner is on the last square).

## Follow-up questions

:::q[mid] How would you support multiple dice, or a "crooked" die that only rolls even numbers?
New `Dice` implementations; the game does not change. Two dice is a composite that sums two rolls. This is the Strategy pattern, and it is also why tests can be deterministic.
:::

:::q[mid] How do you add special squares (skip a turn, swap places with the leader)?
Generalise `Jump` into a `Square` effect interface with `apply(GameState, Player)`, and store effects per square. The game asks the board for the effect after each move. Keep the effect list ordered and well defined (does a swap trigger the destination's ladder?).
:::

:::q[senior] Turn this into an online multiplayer game service. What changes?
The game becomes a state machine persisted per game id; moves arrive as commands over WebSockets. The server rolls the dice (never trust the client), validates that it is the player's turn, applies the move atomically (single-threaded per game, for example by routing all commands for a game to one actor or partition), and broadcasts the new state. Store the move log for replay and disputes. Handle disconnects with turn timeouts, and make commands idempotent with a sequence number.
:::

:::q[senior] What is the expected number of turns to finish, and how would you compute it?
Model the board as a Markov chain over squares with transition probabilities from the die and jumps; the expected steps to absorption solves a linear system, or iterate a DP over turns until the probability mass at the last square converges. A quick Monte Carlo simulation with the seeded game here is a good sanity check.
:::

:::note Tested
Source: `code/lld/SnakeLadderDemo.java`. Tests cover ladders, bonus roll on six, exact finish, three-sixes forfeit, chained jumps, cycle and invalid jump rejection, and 500 seeded random games.
:::
