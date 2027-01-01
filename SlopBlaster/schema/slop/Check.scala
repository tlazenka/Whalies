package slop

import scala.collection.mutable.ListBuffer

/** What has to be so about a world before anything is written from it: every name that it uses is there, its numbers
  * are numbers and its conditions are conditions, its names are fit for C, for SQL and for Idris, what it counts of its
  * log is something that the log has, and it keeps to what a design has to keep to. It says all that is wrong at once,
  * in words.
  */
object Check:

  /** Names that C or SQL have taken. A component or a column is a name in both, and a tunable in C. */
  private val takenByC = Set(
    "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum", "extern", "float",
    "for", "goto", "if", "inline", "int", "long", "register", "restrict", "return", "short", "signed", "sizeof", "static",
    "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while", "bool", "true", "false", "errno",
    "stdin", "stdout", "stderr", "offsetof")

  private val takenBySQL = Set(
    "abort", "action", "add", "after", "all", "alter", "always", "analyze", "and", "as", "asc", "attach", "autoincrement",
    "before", "begin", "between", "by", "cascade", "case", "cast", "check", "collate", "column", "commit", "conflict",
    "constraint", "create", "cross", "current", "current_date", "current_time", "current_timestamp", "database",
    "default", "deferrable", "deferred", "delete", "desc", "detach", "distinct", "do", "drop", "each", "else", "end",
    "escape", "except", "exclude", "exclusive", "exists", "explain", "fail", "filter", "first", "following", "for",
    "foreign", "from", "full", "generated", "glob", "group", "groups", "having", "if", "ignore", "immediate", "in",
    "index", "indexed", "initially", "inner", "insert", "instead", "intersect", "into", "is", "isnull", "join", "key",
    "last", "left", "like", "limit", "match", "materialized", "natural", "no", "not", "nothing", "notnull", "null",
    "nulls", "of", "offset", "on", "or", "order", "others", "outer", "over", "partition", "plan", "pragma", "preceding",
    "primary", "query", "raise", "range", "recursive", "references", "regexp", "reindex", "release", "rename", "replace",
    "restrict", "returning", "right", "rollback", "row", "rows", "savepoint", "select", "set", "table", "temp",
    "temporary", "then", "ties", "to", "transaction", "trigger", "unbounded", "union", "unique", "update", "using",
    "vacuum", "values", "view", "virtual", "when", "where", "window", "with", "without")

  /** The tables and views that every file has, and what the C of a game calls its own things. */
  private val ownTables =
    Set("meta", "tunable", "actor", "role", "member", "kind", "event", "story", "change", "retry", "box", "ungenerous",
      "hit_rule", "near", "meeting", "now", "tally", "difficulty", "tuned")
  private val ownNames =
    Set("world", "game", "tables", "tunables", "kinds", "keys", "outcomes", "sql", "apply", "rules", "broken", "outcome", "status", "tune",
      "adds", "adjustments", "counts")

  /** So long is the longest sentence of the story that is shown whole where a game is played: the terminal and the
    * window keep a line of 128 characters for one (text/text.c, window/window.c).
    */
  private val longestSentence = 127

  /** What Slop.Hit calls its own things, where a name that is written for a game could be the same. */
  private val takenByHit = Set("noUnfairHit")

  private def lower(text: String): String = text.toLowerCase(java.util.Locale.ROOT)

  /** A side as it is spoken of: a player, an enemy, a hazard, a target. */
  private def withArticle(side: Side): String = (if side == Side.Enemy then "an " else "a ") + lower(side.toString)

  /** How a box of a kind has to lie for a side, so that it is generous to whoever plays: inside what is seen where the
    * player can be hurt and where what is against the player hits, and around it where the player hits and where the
    * others can be hurt. One that lies inside also keeps away from the edges, and is small. The file holds its boxes
    * to the same (its view `ungenerous`), and so does the Idris (Slop.Hit).
    */
  private def liesInside(side: Side, kind: String): Boolean = (side == Side.Player) == (kind == "hurt")

  /** Which side hits which. Slop.Hit has the same four as CanHit. */
  private def canHit(hitter: Side, hurt: Side): Boolean = (hitter, hurt) match
    case (Side.Player, Side.Enemy) => true
    case (Side.Player, Side.Target) => true
    case (Side.Enemy, Side.Player) => true
    case (Side.Hazard, Side.Player) => true
    case _ => false

  /** What a design has to keep to so that it is fair to whoever plays, which is more than making sense. There is one
    * such rule so far, that boxes are generous: nobody is hit by what does not seem to touch them, and nobody misses
    * what they seem to have got. And where the player can be hurt, and where something hits the player, is small: no
    * more than the part of what is seen that the world says, across and down. Another rule has its place beside it.
    */
  private def design(world: World): List[String] =
    val wrong = ListBuffer[String]()
    for c <- world.components do
      for side <- c.side do
        val body = Boxes.seenOf(world, c)
        val oneIn = (if side == Side.Player then world.hurtIn else world.hitIn).toLong
        for kind <- List("hit", "hurt") do
          val what = "where " + c.name + (if kind == "hit" then " hits" else " can be hurt")
          val within = liesInside(side, kind)
          for f <- (if kind == "hit" then c.hits else c.hurts) do
            if f.around == within then
              wrong += what + " has to lie " + (if within then "inside" else "around") + " what is seen of it, for it is " +
                withArticle(side) + ": that is what is generous to whoever plays"
            else if within then
              val box = Boxes.placed(f, body)
              if List(f.left, f.top, f.right, f.bottom).exists(n => n < world.grace) then
                wrong += what + " has to keep " + world.grace.toString + " away from every edge of what is seen of it: that is what is generous to whoever plays"
              if box.w * oneIn > body.w || box.h * oneIn > body.h then
                wrong += what + " has to be no more than one part in " + oneIn.toString + " of what is seen of it, across and down: that is what is generous to whoever plays"
    wrong.toList

  private def isName(text: String): Boolean = text.matches("[a-z][a-z0-9_]*")

  /** Where an expression stands, and so what it may speak of. */
  private final case class Spot(
      world: World,
      where: String,
      mine: Component,
      its: Option[Component],
      that: Option[Component],
      args: Boolean,
      sql: Boolean)

  /** Everything that is wrong with a world; nothing if it can be written. */
  def of(world: World): List[String] =
    val wrong = ListBuffer[String]()
    def no(message: String): Unit = wrong += world.id + ": " + message

    def named(what: String, name: String): Unit =
      if !isName(name) then no(what + " \"" + name + "\" is no name: small letters, digits and _, with a letter first")
    def once(what: String, names: List[String]): Unit =
      for name <- names.distinct do
        if names.count(other => other == name) > 1 then no("there is more than one " + what + " \"" + name + "\"")
    def told(what: String, text: String): Unit =
      if text.contains("\n") || text.contains("*/") then no("what " + what + " says has a line break or a */ in it")

    named("the game", world.id)
    told("the game", world.says)
    told("the game", world.title)
    if world.ticksPerSecond <= 0 then no("it has to tick at least once in a second")
    if world.cell <= 0 then no("a cell has to have at least one part")
    if world.grace < 1 then no("a box that lies inside what is seen has to keep at least one part away from its edges")
    if world.playedBy.nonEmpty then
      if !isName(world.playedBy) || takenByC.contains(world.playedBy) then no("\"" + world.playedBy + "\" is no name for a function in C")
      if world.machines.nonEmpty || world.rules.nonEmpty then
        no(world.playedBy + " plays it, and it has machines or rules as well: it is one or the other")
    if world.hurtIn < 1 || world.hitIn < 1 then
      no("a box that lies inside what is seen is no more than one part in so many of it, and that is 1 or more: with 1 it can be all that the edges leave")

    // ---- names
    for t <- world.tunables do
      named("the tunable", t.name)
      told(t.name, t.says)
      if takenByC.contains(t.name) then no("C has taken the name of the tunable \"" + t.name + "\"")
    once("tunable", world.tunables.map(t => t.name))
    once("component", world.components.map(c => c.name))
    once("event", "tick" :: world.events.map(e => e.name))
    for c <- world.components do
      named("the component", c.name)
      told(c.name, c.says)
      if takenByC.contains(c.name) || takenBySQL.contains(c.name) || ownTables.contains(c.name) || ownNames.contains(c.name) then
        no("the name of the component \"" + c.name + "\" is taken: by C, by SQL, or by what every game has")
      val madeUp = List("some_", "broken_", "box_").exists(start => c.name.startsWith(start)) ||
        List("_states", "_columns", "_takes").exists(end => c.name.endsWith(end))
      if madeUp then no("the name of the component \"" + c.name + "\" is like one that is made up for every game")
      if c.columns.isEmpty then no(c.name + " has no columns")
      once("column of " + c.name, "id" :: "state" :: c.columns.map(column => column.name))
      once("state of " + c.name, c.states.map(s => s.name))
      for column <- c.columns do
        named("the column of " + c.name, column.name)
        told(c.name + "." + column.name, column.says)
        if takenByC.contains(column.name) || takenBySQL.contains(column.name) then
          no("C or SQL has taken the name of the column \"" + column.name + "\" of " + c.name)
      for s <- c.states do
        named("the state of " + c.name, s.name)
        told(c.name + "." + s.name, s.story)
        if s.story.contains("$") || s.story.contains("%") then
          no("the story of " + c.name + "." + s.name + " has a $ or a % in it, and those stand for numbers that only a change has")
        if s.glyph < ' ' || s.glyph > '~' then no("the glyph of " + c.name + "." + s.name + " is no character that every terminal has")
      if c.glyph < ' ' || c.glyph > '~' then no("the glyph of " + c.name + " is no character that every terminal has")
      val drawn = c.glyph != ' ' || c.states.exists(s => s.glyph != ' ')
      val placed = c.columns.exists(column => column.name == "x") && c.columns.exists(column => column.name == "y")
      if drawn && !placed then no(c.name + " has a glyph, and no x and y to say where it is")
    for e <- world.events do
      named("the event", e.name)
      told(e.name, e.says)
      if e.source == Source.Clock then no("the event \"" + e.name + "\" cannot be a clock: there is one, the tick")
      if e.source != Source.Input && e.keys.nonEmpty then no("the event \"" + e.name + "\" has keys, and nobody sends it")
    once("key", world.events.flatMap(e => e.keys))
    // What C calls things: no two of them may come out the same, and neither may two fields of the world.
    val inC = ("tick" :: world.events.map(e => e.name)) ++ List("kinds", "changes", "adjusts", "boxes", "cell", "grace", "hurt_in", "hit_in") ++
      world.components.filter(c => c.states.nonEmpty).map(c => "became_" + c.name) ++
      world.components.flatMap(c => c.states.map(s => c.name + "_" + s.name)) ++
      world.components.filter(c => c.side.isDefined).flatMap(c =>
        List("box_" + c.name + "_body") ++ (if c.hits.nonEmpty then List("box_" + c.name + "_hit") else Nil) ++
          (if c.hurts.nonEmpty then List("box_" + c.name + "_hurt") else Nil)
      )
    once("name in C, of an event, of a state or of a box,", inC)
    once("field of the world in C", List("now", "tune", "adds", "nbox", "box", "box_changed") ++
      world.components.flatMap(c => List(c.name, "n" + c.name, c.name + "_changed")))

    // ---- expressions
    def column(spot: Spot, row: Row, name: String): Unit =
      val component = row match
        case Row.Mine => Some(spot.mine)
        case Row.Its => spot.its
        case Row.That => spot.that
      component match
        case None => no(spot.where + " speaks of a row that is not there: " + row.toString.toLowerCase + "." + name)
        case Some(c) =>
          if name != "id" && !c.columns.exists(column => column.name == name) then
            no(spot.where + ": " + c.name + " has no column \"" + name + "\"")

    def number(spot: Spot, e: Expr): Unit = e match
      case Expr.Num(_) => ()
      case Expr.Tune(name) =>
        if !world.tunables.exists(t => t.name == name) then no(spot.where + ": there is no tunable \"" + name + "\"")
      case Expr.Now => if spot.sql then no(spot.where + " asks which tick it is, and has to hold in the file, where no tick is being played")
      case Expr.Arg(index) =>
        if !spot.args then no(spot.where + " asks what an event carries, and there is no event")
        if index != 0 && index != 1 then no(spot.where + ": an event carries two numbers, 0 and 1")
      case Expr.Col(row, name) => column(spot, row, name)
      case Expr.Bin(op, left, right) =>
        if !Set("+", "-", "*").contains(op) then no(spot.where + ": \"" + op + "\" is none of + - *")
        number(spot, left)
        number(spot, right)
      case Expr.If(cond, yes, other) =>
        condition(spot, cond)
        number(spot, yes)
        number(spot, other)
      case Expr.Counted(_, _) | Expr.GoneBack =>
        no(spot.where + " asks the log, and only what a game counts and what follows from that does")
      case _ => no(spot.where + " has something that is so or not where a number is wanted")

    def condition(spot: Spot, e: Expr): Unit = e match
      case Expr.Is(row, states) =>
        val component = row match
          case Row.Mine => Some(spot.mine)
          case Row.Its => spot.its
          case Row.That => spot.that
        component match
          case None => no(spot.where + " asks for the state of a row that is not there")
          case Some(c) =>
            if states.isEmpty then no(spot.where + " asks whether " + c.name + " is in one of no states")
            for s <- states do
              if !c.states.exists(state => state.name == s) then no(spot.where + ": " + c.name + " has no state \"" + s + "\"")
      case Expr.Cmp(op, left, right) =>
        if !Set("==", "!=", "<", "<=", ">", ">=").contains(op) then no(spot.where + ": \"" + op + "\" compares nothing")
        number(spot, left)
        number(spot, right)
      case Expr.And(parts) =>
        if parts.isEmpty then no(spot.where + " has an \"all\" of nothing")
        for part <- parts do condition(spot, part)
      case Expr.Or(parts) =>
        if parts.isEmpty then no(spot.where + " has an \"any\" of nothing")
        for part <- parts do condition(spot, part)
      case Expr.Not(inner) => condition(spot, inner)
      case Expr.Touch(hitter, hurt) =>
        if spot.sql then no(spot.where + " asks whether boxes touch, and has to hold in the file, where nothing is being played")
        else if hitter == hurt || hitter == Row.That || hurt == Row.That then
          no(spot.where + " asks about a hit that is not between mine and its, the two rows of a rule")
        else
          spot.its match
            case None => no(spot.where + " asks about a hit, and has one row: it takes a rule, which has two")
            case Some(other) =>
              val a = if hitter == Row.Mine then spot.mine else other
              val b = if hurt == Row.Mine then spot.mine else other
              if a.hits.isEmpty then no(spot.where + ": " + a.name + " has no box to hit with")
              if b.hurts.isEmpty then no(spot.where + ": " + b.name + " has no box to be hurt in")
              for from <- a.side do
                for to <- b.side do
                  if !canHit(from, to) then
                    no(spot.where + ": " + a.name + " is " + withArticle(from) + " and " + b.name + " " + withArticle(to) +
                      ", and the one does not hit the other")
      case Expr.Exists(name, cond) =>
        if spot.that.isDefined then no(spot.where + " has a \"some\" in a \"some\"")
        world.components.find(c => c.name == name) match
          case None => no(spot.where + ": there is no component \"" + name + "\"")
          case Some(c) => condition(spot.copy(that = Some(c)), cond)
      case _ => no(spot.where + " has a number where something that is so or not is wanted")

    def component(where: String, name: String): Option[Component] =
      val found = world.components.find(c => c.name == name)
      if found.isEmpty then no(where + ": there is no component \"" + name + "\"")
      found

    def emitted(where: String, emit: Emit, its: Boolean): Unit =
      world.events.find(e => e.name == emit.event) match
        case None => no(where + " tells of \"" + emit.event + "\", which is no event")
        case Some(e) => if e.source != Source.Game then no(where + " tells of \"" + emit.event + "\", which is for those who play to send")
      if emit.to == To.Its && !its then no(where + " tells the other row, and there is none")

    // ---- machines
    for c <- world.components do
      for column <- c.columns do
        for check <- column.check do
          condition(Spot(world, "the check of " + c.name + "." + column.name, c, None, None, false, true), check)
    for (t, n) <- world.machines.zipWithIndex do
      val where = "line " + (n + 1).toString + " of the machines, " + t.component + " on " + t.on
      if t.on != "tick" && !world.events.exists(e => e.name == t.on) then no(where + ": there is no event \"" + t.on + "\"")
      for c <- component(where, t.component) do
        val spot = Spot(world, where, c, None, None, true, false)
        if c.states.isEmpty && (t.states.nonEmpty || t.next.isDefined) then no(where + ": " + c.name + " has no states")
        for s <- t.states ++ t.next.toList do
          if c.states.nonEmpty && !c.states.exists(state => state.name == s) then no(where + ": " + c.name + " has no state \"" + s + "\"")
        for guard <- t.guard do condition(spot, guard)
        once("column that " + where + " sets,", t.sets.map(pair => pair._1))
        for (name, value) <- t.sets do
          if !c.columns.exists(column => column.name == name) then no(where + ": " + c.name + " has no column \"" + name + "\" to set")
          number(spot, value)
        for emit <- t.emits do emitted(where, emit, false)
    for r <- world.rules do
      val where = "the rule " + r.name
      named("the rule", r.name)
      told(r.name, r.says)
      if r.emits.isEmpty then no(where + " tells nobody anything")
      for mine <- component(where, r.mine) do
        for its <- component(where, r.its) do
          condition(Spot(world, where, mine, Some(its), None, false, false), r.when)
      for emit <- r.emits do emitted(where, emit, true)
    once("rule", world.rules.map(r => r.name))
    for n <- world.never do
      val where = "the never " + n.name
      named("the never", n.name)
      told(n.name, n.says)
      for mine <- component(where, n.mine) do
        for its <- component(where, n.its) do
          condition(Spot(world, where, mine, Some(its), None, false, true), n.when)
    once("never", world.never.map(n => n.name))
    for o <- world.outcomes do
      val where = "the outcome " + o.name
      named("the outcome", o.name)
      told(o.name, o.says)
      for c <- component(where, o.component) do
        condition(Spot(world, where, c, None, None, false, false), Expr.Is(Row.Mine, o.states))
    once("outcome", world.outcomes.map(o => o.name))
    for hero <- component("the status", world.status.component) do
      for gauge <- world.status.gauges do
        if !gauge.label.matches("[A-Za-z0-9 ]+") then no("the gauge \"" + gauge.label + "\" is called something that is not letters, digits and blanks")
        if gauge.per <= 0 then no("the gauge \"" + gauge.label + "\" is divided by nothing, or less")
        number(Spot(world, "the gauge " + gauge.label, hero, None, None, false, false), gauge.value)

    // ---- what the game counts of its log, and what it adds to what is tuned because of that. The log is asked with
    // numbers, the tick, + - *, how often it has a line of a kind, and how often the game was gone back to. What the
    // game adds can follow from what else is tuned as well, and what it counts follows from the log alone.
    val counted = world.events.map(e => e.name) ++ world.components.flatMap(c => c.states.map(s => c.name + "." + s.name))
    def asked(where: String, e: Expr, tuned: Boolean): Unit = e match
      case Expr.Num(_) => ()
      case Expr.Now => ()
      case Expr.GoneBack => ()
      case Expr.Tune(name) =>
        if !tuned then no(where + " asks what " + name + " is tuned to, and what is counted follows from the log alone")
        else if !world.tunables.exists(t => t.name == name) then no(where + ": there is no tunable \"" + name + "\"")
      case Expr.Bin(op, left, right) =>
        if !Set("+", "-", "*").contains(op) then no(where + ": \"" + op + "\" is none of + - *")
        asked(where, left, tuned)
        asked(where, right, tuned)
      case Expr.Counted(kinds, within) =>
        if kinds.isEmpty then
          no(where + " counts lines of no kind: often and reached take at least one, and lately takes what one of those two gives")
        if within < 0 then no(where + " counts the lines of fewer ticks than none")
        for kind <- kinds do
          if !counted.contains(kind) then
            no(where + " counts \"" + kind + "\", and the log has no such line: an event is one, and a state that a row gets to, as in \"swimmer.stung\"")
      case _ => no(where + " asks the log for something that is not made of numbers, the tick, and what the log counts")
    // What comes of it as long as nothing has happened: the log has no line, and the game has not been gone back to.
    def atTheStart(e: Expr): Long = e match
      case Expr.Num(value) => value
      case Expr.Tune(name) => world.tunables.find(t => t.name == name).map(t => t.value).getOrElse(0L)
      case Expr.Bin(op, left, right) =>
        val a = atTheStart(left)
        val b = atTheStart(right)
        if op == "+" then a + b else if op == "-" then a - b else a * b
      case _ => 0L
    for c <- world.counts do
      named("what is counted", c.name)
      told(c.name, c.says)
      if c.says.isEmpty then no("nothing says what \"" + c.name + "\" counts")
      asked("what is counted as " + c.name, c.value, false)
    once("count", world.counts.map(c => c.name))
    if world.difficulty.nonEmpty && world.looksEvery < 1 then
      no("something follows from its log, so it has to look at its log once in so many ticks: at least once in every one")
    for f <- world.difficulty do
      val where = "what the game adds to " + f.tunable
      told(where, f.says)
      if !world.tunables.exists(t => t.name == f.tunable) then no(where + ": there is no tunable \"" + f.tunable + "\"")
      if f.says.length < 2 || !f.says.endsWith(".") then
        no(where + " has to say its rule as a sentence, with a full stop at the end: the story goes on from there")
      if List("#", "$", "%").exists(mark => f.says.contains(mark)) then
        no("the rule of " + where + " has a #, a $ or a % in it, and those stand for numbers in a story")
      if f.least > 0 || f.most < 0 || f.least == f.most then
        no(where + " has to lie between a least that is not more than nothing and a most that is not less, which are not the same: so that it can be nothing, and something")
      asked(where, f.adds, true)
      // The story says the rule and the two numbers, which are no longer than the least and the most.
      val digits = math.max(f.least.toString.length, f.most.toString.length)
      val sentence = f.says.length - 1 + ": the game adds  to  now, and added  before.".length + f.tunable.length + 2 * digits
      if sentence > longestSentence then
        no("the rule of " + where + " makes a sentence of " + sentence.toString + " characters in the story, with what is added, and the longest that is shown whole has " +
          longestSentence.toString)
      for name <- Write.tunesOf(f.adds) do
        if world.difficulty.exists(other => other.tunable == name) then
          no(where + " asks what " + name + " is tuned to, and the game adds to that as well: what follows from the log does not follow from something else that does")
      val first = atTheStart(f.adds)
      if first != 0 then
        no(where + " is " + first.toString + " as long as nothing has happened, and has to be nothing then: a game begins as it is tuned")
    once("rule for what the game adds to", world.difficulty.map(f => f.tunable))

    // ---- sides and boxes: what a box can be at all. Whether it is generous is for the design to answer, below.
    for c <- world.components do
      c.side match
        case None =>
          if c.seen.isDefined || c.hits.nonEmpty || c.hurts.nonEmpty then
            no(c.name + " has boxes, and is on no side: it has to be a player, an enemy, a hazard or a target")
        case Some(side) =>
          val body = Boxes.seenOf(world, c)
          if !c.columns.exists(column => column.name == "x") || !c.columns.exists(column => column.name == "y") then
            no(c.name + " is " + withArticle(side) + ", and has no x and y to say where it is")
          if body.w <= 0 || body.h <= 0 then no("nothing is seen of " + c.name + ": what is seen has to be wide and high")
          if side == Side.Hazard && c.hurts.nonEmpty then no(c.name + " is a hazard, and a hazard cannot be hurt: what can is an enemy")
          if side == Side.Target && c.hits.nonEmpty then no(c.name + " is a target, and a target does not hit: what does is an enemy")
          for kind <- List("hit", "hurt") do
            val what = "where " + c.name + (if kind == "hit" then " hits" else " can be hurt")
            val said = if kind == "hit" then c.hits else c.hurts
            for f <- said do
              if List(f.left, f.top, f.right, f.bottom).exists(n => n < 0) then
                no(what + " is said by how far it is from the edges of what is seen, and that is not less than nothing")
              if !f.around && (f.left + f.right >= body.w || f.top + f.bottom >= body.h) then
                no(what + " leaves nothing of what is seen: in a state in which it is to have no box, it is not said to have one")
              for s <- f.states do
                if !c.states.exists(state => state.name == s) then no(what + ": " + c.name + " has no state \"" + s + "\"")
            for state <- Boxes.statesOf(c) do
              if said.count(f => f.states.isEmpty || f.states.contains(state)) > 1 then
                no(what + " is said more than once" + (if state.nonEmpty then " for the state \"" + state + "\"" else ""))

    // ---- what a design has to keep to
    for message <- design(world) do no(message)

    // ---- the level
    if world.level.rows.isEmpty || world.width == 0 then no("its level has no cells")
    for (line, y) <- world.level.rows.zipWithIndex do
      if line.length != world.width then no("row " + y.toString + " of the level is not as wide as the first")
      for ch <- line.distinct do
        if ch != ' ' && !world.level.legend.contains(ch) then no("row " + y.toString + " of the level has a '" + ch.toString + "', which stands for nothing")
    for (ch, places) <- world.level.legend.toList.sortBy(pair => pair._1) do
      val where = "'" + ch.toString + "' in the level"
      if ch == ' ' then no("a blank in the level is nothing, and cannot stand for something")
      for place <- places do
        for c <- component(where, place.component) do
          if !c.columns.exists(column => column.name == "x") || !c.columns.exists(column => column.name == "y") then
            no(where + " puts a " + c.name + " somewhere, and that has no x and y")
          for s <- place.state do
            if !c.states.exists(state => state.name == s) then no(where + ": " + c.name + " has no state \"" + s + "\"")
          for (name, _) <- place.sets do
            if !c.columns.exists(column => column.name == name) then no(where + ": " + c.name + " has no column \"" + name + "\"")

    // ---- what is written for it in Idris: no two names the same, and none that Slop.Hit has
    if wrong.isEmpty then
      val inIdris = Write.idrisNames(world)
      once("name in Idris, of a box, of a rule or of what is proved of them,", inIdris)
      for name <- inIdris.distinct do
        if takenByHit.contains(name) then no("what is written for it in Idris would have the name \"" + name + "\", which Slop.Hit has taken")

    // ---- what C can take: a string of 4095 characters, and each statement is one
    if wrong.isEmpty then
      for chunk <- Write.sql(world) do
        if chunk.map(line => line.length + 2).sum > 4000 then
          no("the statement that begins \"" + chunk.head + "\" is too long for a C compiler, which has to take 4095 characters and no more")
    wrong.toList
