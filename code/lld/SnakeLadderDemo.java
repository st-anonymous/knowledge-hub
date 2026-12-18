import java.util.*;

public class SnakeLadderDemo {

    // ==== model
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
    // ==== board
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
    // ==== game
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
    // ==== end

    public static void main(String[] args) {
        Board b = new Board(30, List.of(new Jump(3, 22), new Jump(5, 8), new Jump(11, 26), new Jump(20, 29),
                                        new Jump(17, 4), new Jump(19, 7), new Jump(27, 1), new Jump(21, 9)));
        Player a = new Player("a", "Asha"), c = new Player("c", "Chen");

        Game g = new Game(b, scripted(3, 2, 6, 1, 4, 2), List.of(a, c), true);
        check(g.playTurn().get(0).to() == 22 && g.position(a) == 22, "ladder 3 -> 22");
        g.playTurn();                                                       // Chen rolls 2
        List<Move> m = g.playTurn();                                        // Asha: 6 -> 28, then 1 -> 29
        check(m.size() == 2 && g.position(a) == 29, "six gives a bonus roll: " + m);
        g.playTurn();                                                       // Chen: 4 -> 6
        m = g.playTurn();                                                   // Asha needs 1, rolls 2
        check(g.position(a) == 29 && m.get(0).note().equals("needs exact roll"), "exact finish");

        Game g2 = new Game(b, scripted(6, 6, 6, 1), List.of(a, c), true);
        m = g2.playTurn();
        check(m.size() == 3 && g2.position(a) == 0 && m.get(2).note().startsWith("three sixes"), "three sixes forfeit");

        Board chain = new Board(20, List.of(new Jump(2, 10), new Jump(10, 15)));
        check(chain.resolve(2) == 15, "chained jumps");
        try { new Board(20, List.of(new Jump(2, 10), new Jump(10, 2))); check(false, "cycle"); } catch (IllegalArgumentException expected) {}
        try { new Board(20, List.of(new Jump(20, 3))); check(false, "jump from last square"); } catch (IllegalArgumentException expected) {}

        int finished = 0;
        for (int seed = 0; seed < 500; seed++) {
            Game r = new Game(b, fair(new Random(seed)), List.of(a, c, new Player("d", "Dev")), seed % 2 == 0);
            Player w = r.playToEnd(10_000);
            if (w != null) { finished++; check(r.position(w) == 30, "winner on last square"); }
            for (Move mv : r.history()) check(mv.to() >= 0 && mv.to() <= 30, "positions in range");
        }
        check(finished == 500, "all random games finish: " + finished);
        System.out.println("Snake and ladder: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
