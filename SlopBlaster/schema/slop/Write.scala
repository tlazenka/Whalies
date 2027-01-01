package slop

import scala.collection.mutable.{LinkedHashMap, ListBuffer}

/** Writes what plays a game: its SQL (the tables of a file, and the world as it begins) and its C (the same tables as
  * structs, and the machines as code). And what holds its boxes and its rules about hits to being generous: its Idris,
  * which does not compile if they are not. All of it is text that somebody can read, and comes out the same every
  * time, down to the last character: the repository keeps it, and a test holds it to what this writes.
  */
object Write:

  /** A kind of line in the log: an event, or a row that gets to a state. */
  final case class Kind(name: String, source: String, story: String, says: String)

  /** A function in C that looks for a row: `some` in a guard, with the rows around it. */
  final case class Helper(mine: String, its: Option[String], component: String, cond: Expr)

  /** Which component each row of an expression is of, and the functions that its `some`s have asked for so far. */
  final class Context(val world: World, val mine: String, val its: Option[String], val that: Option[String],
      val helpers: LinkedHashMap[Helper, Int]):
    def component(row: Row): String = row match
      case Row.Mine => mine
      case Row.Its => its.getOrElse(mine)
      case Row.That => that.getOrElse(mine)

  def upper(text: String): String = text.toUpperCase(java.util.Locale.ROOT)

  /** The columns of a component as its table and its rows have them, after the id. */
  def fields(c: Component): List[String] = (if c.states.nonEmpty then List("state") else Nil) ++ c.columns.map(column => column.name)

  /** A name with a capital letter first */
  def title(name: String): String = if name.isEmpty then "" else upper(name.substring(0, 1)) + name.substring(1)

  /** The kind of line for a number that has been changed from outside. `row` is what a row of the table is called. */
  def changed(table: String, column: String, row: String): Kind =
    Kind(table + ":" + column, "SLOP_CHANGE", "The " + column + " of " + table + " # is $ now, and was %.",
      "The " + column + " of " + row + " has been changed from outside.")

  /** Every kind of line, the clock first: the events as they are written down, then the states of each component, then
    * what can be changed from outside: the numbers of its rows, a row that is put in or taken out, what is tuned, and
    * the boxes. And last what the game adds to what is tuned because of its log.
    */
  def kinds(world: World): List[Kind] =
    val events = world.events.map(e => Kind(e.name, if e.source == Source.Input then "SLOP_INPUT" else "SLOP_GAME", "", e.says))
    val states = world.components.flatMap(c => c.states.map(s => Kind(c.name + "." + s.name, "SLOP_STATE", s.story, "")))
    val rows = world.components.flatMap(c =>
      c.columns.map(column => changed(c.name, column.name, "a row of " + c.name)) ++ List(
        Kind(c.name + "+", "SLOP_CHANGE", "There is a new " + c.name + ", #.", "A row of " + c.name + " has been put into the world from outside."),
        Kind(c.name + "-", "SLOP_CHANGE", title(c.name) + " # is gone.", "A row of " + c.name + " has been taken out of the world from outside.")
      )
    )
    val tuned = world.tunables.map(t => Kind("tune:" + t.name, "SLOP_CHANGE", t.name + " is $ now, and was %.", t.name + " has been tuned from outside."))
    val boxes = if Boxes.of(world).nonEmpty then List("x", "y", "w", "h").map(column => changed("box", column, "a box")) else Nil
    val adjusted = world.difficulty.map(f =>
      Kind("adjust:" + f.tunable, "SLOP_DIFFICULTY", f.says.dropRight(1) + ": the game adds $ to " + f.tunable + " now, and added % before.",
        "The game adds something else to " + f.tunable + " than it did, because of its log."))
    Kind("tick", "SLOP_CLOCK", "", Tick.says) :: (events ++ states ++ rows ++ tuned ++ boxes ++ adjusted)

  // ---- expressions. What binds tighter has the higher number, and what binds less tightly than its place asks for gets
  // brackets.

  val ATOM = 7
  val NOT = 6
  val MUL = 5
  val ADD = 4
  val CMP = 3
  val AND = 2
  val OR = 1
  val IF = 0

  def wrap(text: String, prec: Int, least: Int): String = if prec >= least then text else "(" + text + ")"

  def rowName(row: Row): String = row match
    case Row.Mine => "mine"
    case Row.Its => "its"
    case Row.That => "that"

  def cExpr(e: Expr, ctx: Context, least: Int = 0): String =
    val g = ctx.world.id
    e match
      case Expr.Num(value) => if value >= 0 then value.toString else "(" + value.toString + ")"
      case Expr.Tune(name) =>
        if ctx.world.difficulty.exists(f => f.tunable == name) then wrap("w->tune." + name + " + w->adds." + name, ADD, least)
        else "w->tune." + name
      case Expr.Now => "w->now"
      case Expr.Arg(index) => if index == 0 then "event->a" else "event->b"
      case Expr.Col(row, column) => rowName(row) + "->" + column
      case Expr.Is(row, states) =>
        val c = ctx.component(row)
        val tests = states.map(s => rowName(row) + "->state == " + upper(g + "_" + c + "_" + s))
        if tests.length == 1 then wrap(tests.head, CMP, least) else wrap(tests.mkString(" || "), OR, least)
      case Expr.Bin(op, left, right) =>
        val p = if op == "*" then MUL else ADD
        wrap(cExpr(left, ctx, p) + " " + op + " " + cExpr(right, ctx, p + 1), p, least)
      case Expr.Cmp(op, left, right) => wrap(cExpr(left, ctx, ADD) + " " + op + " " + cExpr(right, ctx, ADD), CMP, least)
      case Expr.And(parts) => wrap(parts.map(part => cExpr(part, ctx, CMP)).mkString(" && "), AND, least)
      case Expr.Or(parts) => wrap(parts.map(part => cExpr(part, ctx, CMP)).mkString(" || "), OR, least)
      case Expr.Not(inner) => wrap("!" + cExpr(inner, ctx, ATOM), NOT, least)
      case Expr.If(cond, yes, no) =>
        wrap(cExpr(cond, ctx, OR) + " ? " + cExpr(yes, ctx, OR) + " : " + cExpr(no, ctx, OR), IF, least)
      case Expr.Exists(component, cond) =>
        val n = ctx.helpers.getOrElseUpdate(Helper(ctx.mine, ctx.its, component, cond), ctx.helpers.size + 1)
        g + "_some_" + n.toString + (if ctx.its.isDefined then "(w, mine, its)" else "(w, mine)")
      case Expr.Touch(hitter, hurt) =>
        def box(row: Row, kind: String): String =
          val c = ctx.world.component(ctx.component(row))
          "&w->box[" + upper(g + "_box_" + c.name + "_" + kind) + (if c.states.nonEmpty then " + " + rowName(row) + "->state" else "") +
            "], " + rowName(row) + "->x, " + rowName(row) + "->y"
        "slop_touch(" + box(hitter, "hit") + ", " + box(hurt, "hurt") + ", " + upper(g) + "_CELL)"
      case Expr.Counted(_, _) => throw IllegalArgumentException("C does not count the lines of the log")
      case Expr.GoneBack => throw IllegalArgumentException("C does not ask how often the game was gone back to")

  def sqlText(text: String): String = "'" + text.replace("'", "''") + "'"

  /** `bare`: in the CHECK of a table, where the columns of the row have no table before them. */
  def sqlExpr(e: Expr, bare: Boolean = false, least: Int = 0): String = e match
    case Expr.Num(value) => if value >= 0 then value.toString else "(" + value.toString + ")"
    case Expr.Tune(name) => "(SELECT comes_to FROM tuned WHERE name = " + sqlText(name) + ")"
    case Expr.Col(row, column) => if bare && row == Row.Mine then column else rowName(row) + "." + column
    case Expr.Is(row, states) =>
      val column = if bare && row == Row.Mine then "state" else rowName(row) + ".state"
      if states.length == 1 then wrap(column + " = " + sqlText(states.head), CMP, least)
      else wrap(column + " IN (" + states.map(s => sqlText(s)).mkString(", ") + ")", CMP, least)
    case Expr.Bin(op, left, right) =>
      val p = if op == "*" then MUL else ADD
      wrap(sqlExpr(left, bare, p) + " " + op + " " + sqlExpr(right, bare, p + 1), p, least)
    case Expr.Cmp(op, left, right) =>
      val sql = if op == "==" then "=" else if op == "!=" then "<>" else op
      wrap(sqlExpr(left, bare, ADD) + " " + sql + " " + sqlExpr(right, bare, ADD), CMP, least)
    case Expr.And(parts) => wrap(parts.map(part => sqlExpr(part, bare, CMP)).mkString(" AND "), AND, least)
    case Expr.Or(parts) => wrap(parts.map(part => sqlExpr(part, bare, CMP)).mkString(" OR "), OR, least)
    case Expr.Not(inner) => wrap("NOT " + sqlExpr(inner, bare, ATOM), NOT, least)
    case Expr.If(cond, yes, no) =>
      "CASE WHEN " + sqlExpr(cond, bare) + " THEN " + sqlExpr(yes, bare) + " ELSE " + sqlExpr(no, bare) + " END"
    case Expr.Exists(component, cond) => "EXISTS (SELECT 1 FROM " + component + " AS that WHERE " + sqlExpr(cond, bare) + ")"
    case Expr.Now => throw IllegalArgumentException("SQL does not know which tick it is")
    case Expr.Arg(_) => throw IllegalArgumentException("SQL has no event at hand")
    case Expr.Touch(_, _) => throw IllegalArgumentException("SQL is not asked here whether boxes touch")
    case Expr.Counted(_, _) => throw IllegalArgumentException("the log is not counted here")
    case Expr.GoneBack => throw IllegalArgumentException("it is not asked here how often the game was gone back to")

  /** What follows from the log, as SQL. `now` is how the tick is said that the log is read up to, and `tuned` how
    * something that can be tuned is. If `lines` says a line, the log is counted up to that line and not up to the end
    * of the tick.
    */
  def logExpr(e: Expr, now: String, tuned: String => String, least: Int = 0, lines: String = ""): String = e match
    case Expr.Num(value) => if value >= 0 then value.toString else "(" + value.toString + ")"
    case Expr.Tune(name) => tuned(name)
    case Expr.Now => now
    case Expr.Bin(op, left, right) =>
      val p = if op == "*" then MUL else ADD
      wrap(logExpr(left, now, tuned, p, lines) + " " + op + " " + logExpr(right, now, tuned, p + 1, lines), p, least)
    case Expr.Counted(kinds, within) =>
      val which =
        if kinds.length == 1 then "kind = " + sqlText(kinds.head)
        else "kind IN (" + kinds.map(name => sqlText(name)).mkString(", ") + ")"
      val upto = if lines.nonEmpty then " AND seq <= " + lines else " AND tick <= " + now
      val since = if within != 0 then " AND tick > " + now + " - " + within.toString else ""
      "(SELECT count(*) FROM event WHERE " + which + upto + since + ")"
    case Expr.GoneBack => "(SELECT coalesce(max(id), 0) FROM retry WHERE tick <= " + now + ")"
    case _ => throw IllegalArgumentException("the log is asked with numbers, what is tuned, the tick, and what it counts")

  /** What can be tuned that an expression asks for, each once, in the order in which it asks. */
  def tunesOf(e: Expr): List[String] = e match
    case Expr.Tune(name) => List(name)
    case Expr.Bin(_, left, right) => (tunesOf(left) ++ tunesOf(right)).distinct
    case _ => Nil

  /** How the file of a game says the tick that it has been played to, and what something is tuned to. */
  val fileNow = "(SELECT tick FROM now)"

  def fileTuned(name: String): String = "(SELECT value FROM tunable WHERE name = " + sqlText(name) + ")"

  /** The query that the game asks for what is to be added: ?1 is how many ticks have been played, and from ?2 on it takes
    * what can be tuned, in the order of tunesOf.
    */
  def followsSql(f: Follows): String =
    val takes = tunesOf(f.adds)
    "SELECT " + logExpr(f.adds, "?1", name => "?" + (takes.indexOf(name) + 2).toString)

  /** What a game counts follows from its log alone. */
  def notTuned(name: String): String = throw IllegalArgumentException("a count asks what " + name + " is tuned to")

  /** The query that says a count as far as a game is played, or shown: ?1 is how many ticks have been played, and ?2
    * how many lines the log has by then.
    */
  def countSql(c: Count): String = "SELECT " + logExpr(c.value, "?1", notTuned, 0, "?2")

  // ---- SQL: pieces of some lines each. The file has them with an empty line between them, and C a string for each.

  def values(rows: List[String]): List[String] =
    rows.zipWithIndex.map((row, i) => "\t" + row + (if i + 1 < rows.length then "," else ";"))

  /** A trigger that refuses something, with a sentence for whoever tried. */
  def raises(name: String, when: String, message: String, says: Option[String] = None): List[String] =
    says.toList ++ List(
      "CREATE TRIGGER " + name + " " + when,
      "BEGIN",
      "\tSELECT RAISE(ABORT, " + sqlText(message) + ");",
      "END;"
    )

  def sql(world: World): List[List[String]] =
    val rows = Seed.of(world)
    val chunks = ListBuffer[List[String]]()
    chunks += List(
      "-- " + world.title + ": " + world.says,
      "--",
      "-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from",
      "-- " + world.source + ": to change it, change that, and run \"make gen\". It takes SQLite 3.25 or later."
    )
    chunks += List(
      "-- What this file is: of which game, of which version of it, and how many ticks have been played",
      "CREATE TABLE meta (",
      "\tkey TEXT PRIMARY KEY,",
      "\tvalue TEXT NOT NULL",
      ") WITHOUT ROWID;"
    )
    chunks += List(
      "-- What can be tuned. The game takes up a change of a value while it runs, and writes it into the log.",
      "CREATE TABLE tunable (",
      "\tname TEXT PRIMARY KEY,",
      "\tvalue INTEGER NOT NULL CHECK (typeof(value) = 'integer'),",
      "\tsays TEXT NOT NULL",
      ") WITHOUT ROWID;"
    )
    if world.tunables.nonEmpty then
      chunks += "INSERT INTO tunable (name, value, says) VALUES" :: values(
        world.tunables.map(t => "(" + sqlText(t.name) + ", " + t.value.toString + ", " + sqlText(t.says) + ")")
      )
    chunks += raises("tunable_stays", "BEFORE UPDATE OF name ON tunable",
      "what can be tuned keeps its name: its value is what can be changed",
      Some("-- What can be tuned is what the game knows: a value can be changed, and nothing else about them"))
    chunks += raises("tunable_no_more", "BEFORE INSERT ON tunable", "what can be tuned is what the game knows: there is no making more of it")
    chunks += raises("tunable_no_less", "BEFORE DELETE ON tunable", "what can be tuned is what the game knows: there is no taking any of it away")
    for c <- world.components do
      val defs = ListBuffer[(String, String)](("id INTEGER PRIMARY KEY", ""))
      if c.states.nonEmpty then
        defs += (("state TEXT NOT NULL DEFAULT " + sqlText(c.states.head.name) + " CHECK (state IN (" +
          c.states.map(s => sqlText(s.name)).mkString(", ") + "))", ""))
      for column <- c.columns do
        val check = "typeof(" + column.name + ") = 'integer'" +
          column.check.map(e => " AND " + sqlExpr(e, true, CMP)).getOrElse("")
        defs += ((column.name + " INTEGER NOT NULL DEFAULT " + column.start.toString + " CHECK (" + check + ")", column.says))
      val lines = defs.toList.zipWithIndex.map((pair, i) =>
        "\t" + pair._1 + (if i + 1 < defs.length then "," else "") + (if pair._2.nonEmpty then " -- " + pair._2 else "")
      )
      chunks += List("-- " + c.says, "CREATE TABLE " + c.name + " (") ++ lines ++ List(");")
      val names = "id" :: fields(c)
      for part <- rows(c.name).grouped(32) do
        chunks += ("INSERT INTO " + c.name + " (" + names.mkString(", ") + ") VALUES") :: values(part.toList.map(row =>
          "(" + (row.id.toString :: (row.state.map(s => sqlText(s)).toList ++ row.values.map(pair => pair._2.toString))).mkString(", ") + ")"
        ))
    val allBoxes = Boxes.of(world)
    if allBoxes.nonEmpty then
      val cell = world.cell.toString
      val grace = world.grace.toString
      val hurtIn = world.hurtIn.toString
      val hitIn = world.hitIn.toString
      val spared = "box.x < body.x + " + grace + " OR box.y < body.y + " + grace + " OR box.x + box.w > body.x + body.w - " + grace +
        " OR box.y + box.h > body.y + body.h - " + grace
      chunks += List(
        "-- What is seen of a row, where it hits, and where it can be hurt: boxes, in parts of a cell, of which a cell has " + cell + ",",
        "-- from the upper left corner of the cell that the row is in. A box that is not wide or not high is none. The game takes",
        "-- up a change of x, y, w or h while it runs, and writes it into the log.",
        "CREATE TABLE box (",
        "\tid INTEGER PRIMARY KEY,",
        "\tcomponent TEXT NOT NULL, -- whose it is",
        "\tstate TEXT NOT NULL, -- in which of its states; empty for all of them",
        "\tkind TEXT NOT NULL CHECK (kind IN ('body', 'hit', 'hurt')), -- what is seen, where it hits, where it can be hurt",
        "\tside TEXT NOT NULL CHECK (side IN ('player', 'enemy', 'hazard', 'target')), -- on which side its rows are",
        "\tx INTEGER NOT NULL CHECK (typeof(x) = 'integer'),",
        "\ty INTEGER NOT NULL CHECK (typeof(y) = 'integer'),",
        "\tw INTEGER NOT NULL CHECK (typeof(w) = 'integer' AND w >= 0),",
        "\th INTEGER NOT NULL CHECK (typeof(h) = 'integer' AND h >= 0),",
        "\tUNIQUE (component, state, kind)",
        ");"
      )
      for part <- allBoxes.grouped(32) do
        chunks += "INSERT INTO box (id, component, state, kind, side, x, y, w, h) VALUES" :: values(part.map(b =>
          "(" + b.id.toString + ", " + List(b.component, b.state, b.kind, b.side).map(t => sqlText(t)).mkString(", ") + ", " +
            List(b.x, b.y, b.w, b.h).map(n => n.toString).mkString(", ") + ")"
        ))
      chunks += raises("box_stays", "BEFORE UPDATE OF id, component, state, kind, side ON box",
        "a box stays whose it is: its x, y, w and h are what can be changed",
        Some("-- The boxes are those that the game knows: one can be moved, and made larger or smaller, and nothing else"))
      chunks += raises("box_no_more", "BEFORE INSERT ON box", "the boxes are those that the game knows: there is no making another")
      chunks += raises("box_no_less", "BEFORE DELETE ON box", "the boxes are those that the game knows: one that is to be none is made 0 wide")
      chunks += List(
        "-- Boxes that are not generous to whoever plays. This has to be empty, and the file sees to it that it stays so. Where",
        "-- the player can be hurt, and where what is against the player hits, lies inside what is seen, with " + grace + " to spare on every",
        "-- side, and is small: no more than one part in " + hurtIn + " of what is seen, across and down, where the player can be hurt, and",
        "-- one part in " + hitIn + " where the others hit. Where the player hits, and where the others can be hurt, covers what is seen.",
        "CREATE VIEW ungenerous AS",
        "SELECT box.id, box.component, box.state, box.kind",
        "FROM box JOIN box AS body ON body.component = box.component AND body.kind = 'body'",
        "WHERE box.kind <> 'body' AND box.w > 0 AND box.h > 0 AND CASE",
        "\tWHEN box.side = 'player' AND box.kind = 'hurt' THEN",
        "\t\t" + spared,
        "\t\tOR box.w * " + hurtIn + " > body.w OR box.h * " + hurtIn + " > body.h",
        "\tWHEN box.side <> 'player' AND box.kind = 'hit' THEN",
        "\t\t" + spared,
        "\t\tOR box.w * " + hitIn + " > body.w OR box.h * " + hitIn + " > body.h",
        "\tELSE",
        "\t\tbox.x > body.x OR box.y > body.y OR box.x + box.w < body.x + body.w OR box.y + box.h < body.y + body.h",
        "\tEND;"
      )
      chunks += List(
        "CREATE TRIGGER box_generous AFTER UPDATE OF x, y, w, h ON box",
        "WHEN EXISTS (SELECT 1 FROM ungenerous WHERE component = NEW.component)",
        "BEGIN",
        "\tSELECT RAISE(ABORT, 'a box has to stay generous: inside what is seen, with " + grace + " to spare, and no more than one part in " + hurtIn + " of it each way where the player can be hurt, or one in " + hitIn + " where others hit; and around what is seen where the player hits and where others can be hurt');",
        "END;"
      )
      val hitting = hitRules(world)
      if hitting.nonEmpty then
        chunks += List(
          "-- Who hits whom: the rules of the game about a hit, in their order, each with the kind of row that hits and the kind",
          "-- that is hurt.",
          "CREATE VIEW hit_rule (id, name, hitter, hurt, says) AS",
          "VALUES"
        ) ++ values(hitting.zipWithIndex.map((hit, i) =>
          "(" + (i + 1).toString + ", " + List(hit._1.name, hit._2.name, hit._3.name, hit._1.says).map(t => sqlText(t)).mkString(", ") + ")"
        ))
        chunks += List(
          "-- How near two rows have to be for a hit to count: for every rule about a hit, every state of the row that hits and",
          "-- every state of the row that is hurt in which both have a box. It counts when the row that is hurt is less than",
          "-- from_left parts to the left of the row that hits, less than from_above above it, and so on, each counted from where",
          "-- the one row is to where the other is. seen_left and the others say the same of what is seen of the two, which is",
          "-- where they are seen to meet.",
          "CREATE VIEW near AS",
          "SELECT hit_rule.id AS id, hit.id AS hit_box, hurt.id AS hurt_box, hit_rule.name AS rule,",
          "\thit.component AS hitter, hit.state AS hitter_state, hurt.component AS hurt, hurt.state AS hurt_state,",
          "\thit.w AS hit_w, hit.h AS hit_h, mine.w AS hitter_w, mine.h AS hitter_h,",
          "\thurt.w AS hurt_w, hurt.h AS hurt_h, theirs.w AS seen_w, theirs.h AS seen_h,",
          "\thurt.x + hurt.w - hit.x AS from_left, hurt.y + hurt.h - hit.y AS from_above,",
          "\thit.x + hit.w - hurt.x AS from_right, hit.y + hit.h - hurt.y AS from_below,",
          "\ttheirs.x + theirs.w - mine.x AS seen_left, theirs.y + theirs.h - mine.y AS seen_above,",
          "\tmine.x + mine.w - theirs.x AS seen_right, mine.y + mine.h - theirs.y AS seen_below",
          "FROM hit_rule",
          "JOIN box AS hit ON hit.component = hit_rule.hitter AND hit.kind = 'hit' AND hit.w > 0 AND hit.h > 0",
          "JOIN box AS hurt ON hurt.component = hit_rule.hurt AND hurt.kind = 'hurt' AND hurt.w > 0 AND hurt.h > 0",
          "JOIN box AS mine ON mine.component = hit_rule.hitter AND mine.kind = 'body'",
          "JOIN box AS theirs ON theirs.component = hit_rule.hurt AND theirs.kind = 'body';"
        )
        def inCells(way: String): String =
          "\t\tCASE WHEN from_" + way + " > 0 THEN (from_" + way + " - 1) / " + cell + " ELSE -((" + cell + " - from_" + way + ") / " + cell +
            ") END AS cells_" + way
        chunks += List(
          "-- What the boxes come to when the game runs. A row is in a cell, and a cell has " + cell + " parts, so a hit counts as far as",
          "-- cells_left cells to the left of the row that hits, cells_above above it, and so on, which is cells of them in all.",
          "-- says is all of it as a sentence. It follows the boxes as they are, so it says what a change of one comes to.",
          "CREATE VIEW meeting AS",
          "SELECT id, hit_box, hurt_box, rule, hitter, hitter_state, hurt, hurt_state,",
          "\tfrom_left, from_above, from_right, from_below, seen_left, seen_above, seen_right, seen_below,",
          "\tcells_left, cells_above, cells_right, cells_below,",
          "\tmax(0, cells_left + cells_right + 1) * max(0, cells_above + cells_below + 1) AS cells,",
          "\trule || ', ' || hitter || CASE WHEN hitter_state = '' THEN '' ELSE ' ' || hitter_state END",
          "\t\t|| ' and ' || hurt || CASE WHEN hurt_state = '' THEN '' ELSE ' ' || hurt_state END",
          "\t\t|| ': the ' || hitter || ' hits in ' || hit_w || ' x ' || hit_h || ' of the ' || hitter_w || ' x ' || hitter_h",
          "\t\t|| ' that is seen of it, and the ' || hurt || ' can be hurt in ' || hurt_w || ' x ' || hurt_h || ' of ' || seen_w || ' x ' || seen_h",
          "\t\t|| '. It counts when the ' || hurt || ' is nearer than ' || from_left || ' parts to the left of the ' || hitter || ', '",
          "\t\t|| from_above || ' above, ' || from_right || ' to the right and ' || from_below || ' below, where what is seen of them meets at '",
          "\t\t|| seen_left || ', ' || seen_above || ', ' || seen_right || ' and ' || seen_below || '. '",
          "\t\t|| CASE",
          "\t\t\tWHEN cells_left + cells_right < 0 OR cells_above + cells_below < 0 THEN 'On the grid it never counts.'",
          "\t\t\tWHEN cells_left = 0 AND cells_above = 0 AND cells_right = 0 AND cells_below = 0 THEN 'On the grid that is the same cell and no other.'",
          "\t\t\tELSE 'On the grid that is ' || ((cells_left + cells_right + 1) * (cells_above + cells_below + 1)) || ' cells: as far as '",
          "\t\t\t\t|| cells_left || ' to the left, ' || cells_above || ' above, ' || cells_right || ' to the right and ' || cells_below || ' below.'",
          "\t\t\tEND AS says",
          "FROM (",
          "\tSELECT *,",
          inCells("left") + ",",
          inCells("above") + ",",
          inCells("right") + ",",
          inCells("below"),
          "\tFROM near",
          ")",
          "ORDER BY id, hit_box, hurt_box;"
        )
    chunks += List(
      "-- Who sends something to the game, or changes its world: somebody at the keys, a program, a language model",
      "CREATE TABLE actor (",
      "\tid INTEGER PRIMARY KEY,",
      "\tname TEXT NOT NULL UNIQUE,",
      "\tkind TEXT NOT NULL CHECK (kind IN ('person', 'llm', 'program'))",
      ");"
    )
    chunks += List(
      "-- What somebody can be to a game. One can be several of these.",
      "CREATE TABLE role (",
      "\tname TEXT PRIMARY KEY,",
      "\tsays TEXT NOT NULL",
      ") WITHOUT ROWID;"
    )
    chunks += "INSERT INTO role (name, says) VALUES" :: values(List(
      "('player', 'sends the game what its keys say')",
      "('viewer', 'watches a game, or goes through its log')",
      "('designer', 'changes the world, while the game runs or between games')"
    ))
    chunks += List(
      "-- Who has been what: the game writes it down when somebody plays, and when somebody changes the world",
      "CREATE TABLE member (",
      "\tactor INTEGER NOT NULL REFERENCES actor (id),",
      "\trole TEXT NOT NULL REFERENCES role (name),",
      "\tPRIMARY KEY (actor, role)",
      ") WITHOUT ROWID;"
    )
    val logged = kinds(world).filter(k => k.source != "SLOP_CLOCK")
    chunks += List(
      "-- What a line of the log can be: something that is sent to the game, something that the game tells itself, a row that",
      "-- gets to another state, something that is changed from outside, or something that the game tunes because of its log",
      "CREATE TABLE kind (",
      "\tname TEXT PRIMARY KEY,",
      "\tsource TEXT NOT NULL CHECK (source IN ('input', 'game', 'state', 'change', 'difficulty')),",
      "\tsays TEXT NOT NULL, -- what it is",
      "\tstory TEXT NOT NULL -- a sentence for whoever reads along, with # for the number of the row, $ for what is there now and % for what was there before; empty if there is nothing to tell",
      ") WITHOUT ROWID;"
    )
    for part <- logged.grouped(16) do
      chunks += "INSERT INTO kind (name, source, says, story) VALUES" :: values(part.map(k =>
        "(" + sqlText(k.name) + ", " + sqlText(k.source.drop(5).toLowerCase(java.util.Locale.ROOT)) + ", " + sqlText(k.says) +
          ", " + sqlText(k.story) + ")"
      ))
    chunks += List(
      "-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row",
      "-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What",
      "-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.",
      "CREATE TABLE event (",
      "\tseq INTEGER PRIMARY KEY, -- in this order",
      "\ttick INTEGER NOT NULL, -- in this tick",
      "\tactor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself",
      "\tkind TEXT NOT NULL CHECK (kind IN (" + logged.map(k => sqlText(k.name)).mkString(", ") + ")),",
      "\tentity INTEGER NOT NULL DEFAULT 0, -- the row that it is for, or 0: every row that listens",
      "\ta INTEGER NOT NULL DEFAULT 0, -- what it carries: of a change, what is there now",
      "\tb INTEGER NOT NULL DEFAULT 0, -- and what was there before",
      "\tcause INTEGER REFERENCES event (seq) -- the line that it comes of, if that is in the log",
      ");"
    )
    chunks += List(
      "-- The lines of a kind, in the order of their ticks: what is counted of the log is found by this, and what is",
      "-- counted of its last ticks without reading the rest",
      "CREATE INDEX event_by_kind ON event (kind, tick, entity);"
    )
    val tps = world.ticksPerSecond
    chunks += List(
      "-- What happens, a sentence each, and when: minutes and seconds",
      "CREATE VIEW story AS",
      "SELECT event.seq, event.tick, printf('%d:%02d', event.tick / " + (60 * tps).toString + ", event.tick / " + tps.toString +
        " % 60) AS time,",
      "\treplace(replace(replace(kind.story, '#', event.entity), '$', event.a), '%', event.b) AS line",
      "FROM event JOIN kind ON kind.name = event.kind",
      "WHERE kind.story <> ''",
      "ORDER BY event.seq;"
    )
    chunks += List(
      "-- What was changed from outside, when, and by whom. A game that has none of it was only played.",
      "CREATE VIEW change AS",
      "SELECT event.seq, event.tick, actor.name AS actor, event.kind, event.entity, event.a AS now, event.b AS was",
      "FROM event JOIN kind ON kind.name = event.kind JOIN actor ON actor.id = event.actor",
      "WHERE kind.source IN ('change', 'state')",
      "ORDER BY event.seq;"
    )
    chunks += List(
      "-- Where the game was gone back to, to be played on from there in a file of its own, which is this one:",
      "-- a row for each time, in the order in which it happened. A game that was never gone back to has none.",
      "CREATE TABLE retry (",
      "\tid INTEGER PRIMARY KEY, -- the first time, the second, and so on",
      "\ttick INTEGER NOT NULL CHECK (tick >= 0), -- the tick that it was gone back to",
      "\tplayed INTEGER NOT NULL CHECK (played >= tick), -- how many ticks had been played by then",
      "\tactor INTEGER REFERENCES actor (id) -- who went back, if they said who they are",
      ");"
    )
    chunks += List(
      "-- How many ticks the file has of the game: what is counted of the log is counted as far as that",
      "CREATE VIEW now (tick) AS",
      "SELECT CAST(value AS INTEGER) FROM meta WHERE key = 'tick';"
    )
    val tally = world.counts.zipWithIndex.map { case (c, i) =>
      (if i > 0 then "UNION ALL " else "") + "SELECT " + (i + 1).toString + ", " + sqlText(c.name) + ", " +
        logExpr(c.value, fileNow, notTuned) + ", " + sqlText(c.says) + (if i + 1 == world.counts.length then ";" else "")
    }
    chunks += List(
      "-- What the log comes to: a number for each thing that the game counts of it",
      "CREATE VIEW tally (id, name, value, says) AS"
    ) ++ (if tally.nonEmpty then tally else List("SELECT 0, '', 0, '' WHERE 0;"))
    val hard = world.difficulty.zipWithIndex.flatMap { case (f, i) =>
      val adds = "coalesce((SELECT a FROM event WHERE kind = " + sqlText("adjust:" + f.tunable) + " ORDER BY seq DESC LIMIT 1), 0)"
      List(
        (if i > 0 then "UNION ALL " else "") + "SELECT " + (i + 1).toString + ", " + sqlText(f.tunable) + ", " + f.least.toString + ", " +
          f.most.toString + ", " + sqlText(f.says) + ",",
        "\tmax(" + f.least.toString + ", min(" + f.most.toString + ", " + logExpr(f.adds, fileNow, fileTuned) + ")),",
        "\t" + adds + ",",
        "\t" + fileTuned(f.tunable) + " + " + adds + (if i + 1 == world.difficulty.length then ";" else "")
      )
    }
    chunks += List(
      "-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or",
      "-- takes from it. It looks at its log once in " + world.looksEvery.toString + " ticks. `wants` is what the log says is to be added, which is no",
      "-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has",
      "-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.",
      "CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS"
    ) ++ (if hard.nonEmpty then hard else List("SELECT 0, '', 0, 0, '', 0, 0, 0 WHERE 0;"))
    chunks += List(
      "-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to",
      "CREATE VIEW tuned (name, value, adds, comes_to) AS",
      "SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)",
      "FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;"
    )
    for n <- world.never do
      chunks += List(
        "-- " + n.says + " So this has to be empty.",
        "CREATE VIEW broken_" + n.name + " AS",
        "SELECT mine.id AS " + n.mine + ", its.id AS " + n.its,
        "FROM " + n.mine + " AS mine JOIN " + n.its + " AS its ON " + sqlExpr(n.when) + ";"
      )
    chunks.toList

  def sqlFile(world: World): String = sql(world).map(chunk => chunk.mkString("\n")).mkString("\n\n") + "\n"

  // ---- C

  /** A number for a text: FNV-1a, as the C has it for the SQL. */
  def digest(text: String): String =
    var h = 0xcbf29ce484222325L
    for b <- text.getBytes(java.nio.charset.StandardCharsets.UTF_8) do h = (h ^ (b & 0xff).toLong) * 0x100000001b3L
    val hex = java.lang.Long.toHexString(h)
    "0000000000000000".substring(hex.length) + hex

  def cText(text: String): String = "\"" + text.replace("\\", "\\\\").replace("\"", "\\\"").replace("\t", "\\t") + "\""

  /** One item to a line, with a comma after all but the last. */
  def listed(items: List[String]): List[String] =
    items.zipWithIndex.map((text, i) => "\t" + text + (if i + 1 < items.length then "," else ""))

  def header(world: World): String =
    val g = world.id
    val big = upper(world.id)
    val out = ListBuffer[String]()
    out ++= List(
      "/*",
      " * " + world.title + " -- " + world.says,
      " *",
      " * SlopBlaster's schema wrote this from " + world.source + ".  To change it, change that, and run",
      " * \"make gen\".",
      " */",
      "#ifndef " + big + "_H",
      "#define " + big + "_H",
      "",
      "#include \"slop.h\"",
      "",
      "/* The kinds of lines in the log: the clock, which is not written down, what is sent to the game, what the game tells",
      " * itself, and a row that gets to another state, which is the BECAME of its table and the number of the state. */",
      "enum {",
      "\t" + big + "_TICK, /* " + Tick.says + " */"
    )
    for e <- world.events do out += "\t" + big + "_" + upper(e.name) + ", /* " + e.says + " */"
    var last = ""
    var count = 0
    for c <- world.components do
      if c.states.nonEmpty then
        val name = big + "_BECAME_" + upper(c.name)
        out += "\t" + name + (if last.nonEmpty then " = " + last + " + " + count.toString else "") + ", /* " +
          c.states.map(s => s.name).mkString(", ") + " */"
        last = name
        count = c.states.length
    val changes = kinds(world).count(k => k.source == "SLOP_CHANGE")
    out += "\t" + big + "_CHANGES" + (if last.nonEmpty then " = " + last + " + " + count.toString else "") +
      ", /* what is changed from outside: " + changes.toString + " kinds, which are found by their names */"
    out += "\t" + big + "_ADJUSTS = " + big + "_CHANGES + " + changes.toString + ", /* what the game tunes because of its log: " +
      world.difficulty.length.toString + " kinds, in the order in which it looks at them */"
    out += "\t" + big + "_KINDS = " + big + "_ADJUSTS + " + world.difficulty.length.toString
    out += "};"
    val allBoxes = Boxes.of(world)
    if allBoxes.nonEmpty then
      out ++= List(
        "",
        "/* The boxes: what is seen of a row, where it hits, and where it can be hurt.  Each of these is where the table of",
        " * boxes has the first of them, and one with states has a box for every state, in their order.  A cell has",
        " * " + big + "_CELL parts.  A box that lies inside what is seen keeps " + big + "_GRACE of them away from its edges, and is no",
        " * more than one part in " + big + "_HURT_IN of what is seen where the player can be hurt, and one in " + big + "_HIT_IN where",
        " * what is against the player hits. */",
        "enum {"
      )
      for c <- world.components do
        for kind <- List("body", "hit", "hurt") do
          for first <- Boxes.first(world, c.name, kind) do
            out += "\t" + upper(g + "_box_" + c.name + "_" + kind) + " = " + first.toString + ","
      out ++= List(
        "\t" + big + "_BOXES = " + allBoxes.length.toString + ",",
        "\t" + big + "_CELL = " + world.cell.toString + ",",
        "\t" + big + "_GRACE = " + world.grace.toString + ",",
        "\t" + big + "_HURT_IN = " + world.hurtIn.toString + ",",
        "\t" + big + "_HIT_IN = " + world.hitIn.toString,
        "};"
      )
    for c <- world.components do
      out += ""
      out += "/* " + c.says + " */"
      if c.states.nonEmpty then
        out += "enum { " + c.states.map(s => upper(g + "_" + c.name + "_" + s.name)).mkString(", ") + " };"
        out += ""
      out += "typedef struct {"
      out += "\tint64_t id;"
      if c.states.nonEmpty then out += "\tint64_t state;"
      for column <- c.columns do out += "\tint64_t " + column.name + "; /* " + column.says + " */"
      out += "} " + g + "_" + c.name + ";"
    out ++= List("", "/* All of it */", "typedef struct {", "\tint64_t now; /* the tick that is being played */")
    if world.tunables.nonEmpty then
      out += "\tstruct {"
      for t <- world.tunables do out += "\t\tint64_t " + t.name + "; /* " + t.says + " */"
      out += "\t} tune;"
    if world.difficulty.nonEmpty then
      out += "\tstruct {"
      for f <- world.difficulty do out += "\t\tint64_t " + f.tunable + ";"
      out += "\t} adds; /* what the game adds to these because of its log: they come to the two together */"
    for c <- world.components do
      out += "\tint64_t n" + c.name + ";"
      out += "\t" + g + "_" + c.name + " *" + c.name + ";"
      out += "\tbool " + c.name + "_changed;"
    if allBoxes.nonEmpty then out ++= List("\tint64_t nbox;", "\tslop_box *box;", "\tbool box_changed;")
    out ++= List("} " + g + "_world;", "", "extern const slop_game " + g + "_game;")
    if world.playedBy.nonEmpty then
      out ++= List(
        "",
        "/* What plays it.  Somebody has written this in C: it hears of everything that is sent, and of the clock. */",
        "void " + world.playedBy + "(void *world, const slop_event *event, slop_out *out);"
      )
    out ++= List("", "#endif")
    out.mkString("\n") + "\n"

  /** The beginning of a loop over the rows of a component, each of which goes by `name`. */
  def loop(g: String, component: String, index: String, name: String): List[String] = List(
    "for (int64_t " + index + " = 0; " + index + " < w->n" + component + "; " + index + "++) {",
    "\tconst " + g + "_" + component + " *" + name + " = &w->" + component + "[" + index + "];"
  )

  def source(world: World): String =
    val g = world.id
    val big = upper(world.id)
    val helpers = LinkedHashMap[Helper, Int]()
    val allKinds = kinds(world)

    // ---- what the rows make of an event
    val apply = ListBuffer[String]()
    for event <- "tick" :: world.events.map(e => e.name) do
      val heard = world.machines.filter(t => t.on == event)
      if heard.nonEmpty then
        apply += "\tcase " + big + "_" + upper(event) + ":"
        for c <- world.components do
          val lines = heard.filter(t => t.component == c.name)
          if lines.nonEmpty then
            val ctx = Context(world, c.name, None, None, helpers)
            apply += "\t\tfor (int64_t i = 0; i < w->n" + c.name + "; i++) {"
            apply += "\t\t\t" + g + "_" + c.name + " *row = &w->" + c.name + "[i];"
            apply += "\t\t\tconst " + g + "_" + c.name + " was = *row, *mine = &was;"
            apply += "\t\t\tif (event->entity && event->entity != mine->id) continue;"
            for (t, n) <- lines.zipWithIndex do
              val tests = (if t.states.nonEmpty then List(Expr.Is(Row.Mine, t.states)) else Nil) ++ t.guard.toList
              val cond = if tests.nonEmpty then cExpr(all(tests*), ctx) else "true"
              apply += "\t\t\t" + (if n == 0 then "if (" else "} else if (") + cond + ") {"
              for (column, value) <- t.sets do apply += "\t\t\t\trow->" + column + " = " + cExpr(value, ctx) + ";"
              for next <- t.next do
                val state = upper(g + "_" + c.name + "_" + next)
                val became = "slop_became(out, " + big + "_BECAME_" + upper(c.name) + " + " + state + ", mine->id);"
                apply += "\t\t\t\trow->state = " + state + ";"
                apply += "\t\t\t\t" +
                  (if t.states.contains(next) || t.states.isEmpty then "if (mine->state != " + state + ") " else "") + became
              if t.sets.nonEmpty || t.next.isDefined then apply += "\t\t\t\tw->" + c.name + "_changed = true;"
              for emit <- t.emits do
                apply += "\t\t\t\tslop_emit(out, " + big + "_" + upper(emit.event) + ", " +
                  (if emit.to == To.Mine then "mine->id" else "0") + ", 0, 0);"
            apply += "\t\t\t}"
            apply += "\t\t}"
        apply += "\t\tbreak;"

    // ---- what rows that meet tell each other
    val rules = ListBuffer[String]()
    for r <- world.rules do
      val ctx = Context(world, r.mine, Some(r.its), None, helpers)
      rules += "\t/* " + r.name + ": " + r.says + " */"
      rules ++= loop(g, r.mine, "i", "mine").map(line => "\t" + line)
      rules ++= loop(g, r.its, "j", "its").map(line => "\t\t" + line)
      rules += "\t\t\tif (" + cExpr(r.when, ctx) + ") {"
      for emit <- r.emits do
        val to = emit.to match
          case To.Mine => "mine->id"
          case To.Its => "its->id"
          case To.All => "0"
        rules += "\t\t\t\tslop_emit(out, " + big + "_" + upper(emit.event) + ", " + to + ", 0, 0);"
      rules ++= List("\t\t\t}", "\t\t}", "\t}")

    // ---- what must never be so
    val broken = ListBuffer[String]()
    for c <- world.components do
      val checked = c.columns.filter(column => column.check.isDefined)
      if checked.nonEmpty then
        val ctx = Context(world, c.name, None, None, helpers)
        broken ++= loop(g, c.name, "i", "mine").map(line => "\t" + line)
        for column <- checked do
          for check <- column.check do
            broken += "\t\tif (" + cExpr(Expr.Not(check), ctx) + ") return \"" + c.name + "." + column.name + "\";"
        broken += "\t}"
    for n <- world.never do
      val ctx = Context(world, n.mine, Some(n.its), None, helpers)
      broken += "\t/* " + n.name + ": " + n.says + " */"
      broken ++= loop(g, n.mine, "i", "mine").map(line => "\t" + line)
      broken ++= loop(g, n.its, "j", "its").map(line => "\t\t" + line)
      broken ++= List("\t\t\tif (" + cExpr(n.when, ctx) + ") return \"" + n.name + "\";", "\t\t}", "\t}")

    // ---- how it has ended
    val outcome = ListBuffer[String]()
    for (o, n) <- world.outcomes.zipWithIndex do
      val ctx = Context(world, o.component, None, None, helpers)
      outcome ++= loop(g, o.component, "i", "mine").map(line => "\t" + line)
      outcome ++= List("\t\tif (" + cExpr(Expr.Is(Row.Mine, o.states), ctx) + ") return " + (n + 1).toString + ";", "\t}")

    // ---- what a player wants to see at a glance
    val hero = world.status.component
    val glance = Context(world, hero, None, None, helpers)
    val numbers = world.status.gauges.map { gauge =>
      val value = cExpr(gauge.value, glance)
      if gauge.per == 1 then "(long long)(" + value + ")" else "(long long)((" + value + ") / " + gauge.per.toString + ")"
    }
    val form = world.status.gauges.map(gauge => gauge.label + " %lld").mkString("  ")

    val out = ListBuffer[String]()
    out ++= List(
      "/*",
      " * " + world.title + " -- its tables, its world as it begins, and its machines (see " + g + ".h).",
      " *",
      " * SlopBlaster's schema wrote this from " + world.source + ".  To change it, change that, and run",
      " * \"make gen\".",
      " */",
      "#include \"" + g + ".h\"",
      "",
      "/* ---- the tables, and where a world has their rows ---- */",
      ""
    )
    for c <- world.components do
      val row = g + "_" + c.name
      if c.states.nonEmpty then
        out += "static const char *const " + row + "_states[] = { " + c.states.map(s => cText(s.name)).mkString(", ") + " };"
      out += "static const slop_column " + row + "_columns[] = {"
      val state =
        if c.states.nonEmpty then
          List("{ \"state\", offsetof(" + row + ", state), " + row + "_states, " + c.states.length.toString + " }")
        else Nil
      out ++= listed(state ++ c.columns.map(column => "{ \"" + column.name + "\", offsetof(" + row + ", " + column.name + "), NULL, 0 }"))
      out += "};"
      out += ""
    val allBoxes = Boxes.of(world)
    if allBoxes.nonEmpty then
      out += "static const slop_column " + g + "_box_columns[] = {"
      out ++= listed(List("x", "y", "w", "h").map(n => "{ \"" + n + "\", offsetof(slop_box, " + n + "), NULL, 0 }"))
      out ++= List("};", "")
    out += "static const slop_table " + g + "_tables[] = {"
    val tableOfBoxes =
      if allBoxes.nonEmpty then
        List("{ \"box\", sizeof(slop_box), offsetof(" + g + "_world, box), offsetof(" + g + "_world, nbox), offsetof(" + g +
          "_world, box_changed),\n\t  4, " + g + "_box_columns, -1, -1, -1, NULL, " + big + "_BOXES, -1, -1, -1 }")
      else Nil
    val tables = world.components.map { c =>
      val names = fields(c)
      val glyphs = if c.states.nonEmpty then c.states.map(s => s.glyph).mkString else c.glyph.toString
      val row = g + "_" + c.name
      def box(kind: String): String = if Boxes.first(world, c.name, kind).isDefined then upper(g + "_box_" + c.name + "_" + kind) else "-1"
      "{ \"" + c.name + "\", sizeof(" + row + "), offsetof(" + g + "_world, " + c.name + "), offsetof(" + g + "_world, n" + c.name +
        "), offsetof(" + g + "_world, " + c.name + "_changed),\n\t  " + names.length.toString + ", " + row + "_columns, " +
        names.indexOf("x").toString + ", " + names.indexOf("y").toString + ", " + names.indexOf("state").toString + ", " +
        cText(glyphs) + ", 0, " + box("body") + ", " + box("hit") + ", " + box("hurt") + " }"
    } ++ tableOfBoxes
    out ++= listed(tables)
    out ++= List("};", "", "static const slop_tunable " + g + "_tunables[] = {")
    out ++= listed(
      if world.tunables.nonEmpty then world.tunables.map(t => "{ \"" + t.name + "\", offsetof(" + g + "_world, tune." + t.name + ") }")
      else List("{ NULL, 0 }")
    )
    out ++= List("};", "", "/* ---- the lines of the log, the keys, and how it can end ---- */", "", "static const slop_kind " + g + "_kinds[] = {")
    out ++= listed(allKinds.map(k => "{ " + cText(k.name) + ", " + k.source + ", " + cText(k.story) + " }"))
    out ++= List("};", "", "static const slop_key " + g + "_keys[] = {")
    val keys = world.events.flatMap(e => e.keys.map(key => "{ " + cText(key) + ", " + big + "_" + upper(e.name) + " }"))
    out ++= listed(if keys.nonEmpty then keys else List("{ NULL, 0 }"))
    out ++= List("};", "", "static const slop_outcome " + g + "_outcomes[] = {")
    out ++= listed(
      if world.outcomes.nonEmpty then world.outcomes.map(o => "{ " + cText(o.name) + ", " + cText(o.says) + " }")
      else List("{ NULL, NULL }")
    )
    out ++= List("};", "", "/* ---- " + g + ".sql, a statement each ---- */", "", "static const char *const " + g + "_sql[] = {")
    for chunk <- sql(world) do
      for (line, i) <- chunk.zipWithIndex do
        out += "\t" + cText(line).dropRight(1) + (if i + 1 == chunk.length then "\"," else "\\n\"")
    out ++= List("\tNULL", "};", "", "/* ---- the machines ---- */")
    val top = out.toList
    out.clear()
    for (helper, n) <- helpers.toList do
      val inside = Context(world, helper.mine, helper.its, Some(helper.component), helpers)
      out ++= List(
        "",
        "static bool " + g + "_some_" + n.toString + "(const " + g + "_world *w, const " + g + "_" + helper.mine + " *mine" +
          helper.its.map(its => ", const " + g + "_" + its + " *its").getOrElse("") + ")",
        "{"
      )
      out ++= loop(g, helper.component, "i", "that").map(line => "\t" + line)
      out ++= List("\t\tif (" + cExpr(helper.cond, inside) + ") return true;", "\t}", "\treturn false;", "}")

    def function(head: String, constant: Boolean, body: List[String], tail: List[String]): List[String] =
      val first = List("", head, "{", "\t" + (if constant then "const " else "") + g + "_world *w = world;")
      val unused = if body.exists(line => line.contains("w->")) then Nil else List("\t(void)w;")
      first ++ unused ++ body ++ tail ++ List("}")

    if world.playedBy.nonEmpty then out ++= List("", "/* " + world.playedBy + " plays it, and somebody has written that. */")
    else
      out ++= function(
        "static void " + g + "_apply(void *world, const slop_event *event, slop_out *out)",
        false,
        (if apply.exists(line => line.contains("out")) then Nil else List("\t(void)out;")) ++
          List("\tswitch (event->kind) {") ++ apply.toList ++ List("\tdefault:", "\t\tbreak;", "\t}"),
        Nil
      )
    out ++= function(
      "static void " + g + "_rules(void *world, slop_out *out)",
      true,
      (if rules.isEmpty then List("\t(void)out;") else Nil) ++ rules.toList,
      Nil
    )
    out ++= function("static const char *" + g + "_broken(const void *world)", true, broken.toList, List("\treturn NULL;"))
    out ++= function("static int " + g + "_outcome(const void *world)", true, outcome.toList, List("\treturn 0;"))
    out ++= function(
      "static void " + g + "_status(const void *world, char *line, size_t size)",
      true,
      List(
        "\tconst " + g + "_" + hero + " *mine = w->" + hero + ";",
        "\tif (!w->n" + hero + ") {",
        "\t\tif (size) line[0] = 0;",
        "\t\treturn;",
        "\t}",
        "\tsnprintf(line, size, " + cText(form) + (if numbers.nonEmpty then ", " + numbers.mkString(", ") else "") + ");"
      ),
      Nil
    )
    out ++= List("", "/* ---- what it counts of its log ---- */")
    val counts = world.counts.map(c => "{ " + cText(c.name) + ", " + cText(c.says) + ",\n\t  " + cText(countSql(c)) + " }")
    out ++= List("", "static const slop_count " + g + "_counts[] = {")
    out ++= listed(if counts.nonEmpty then counts else List("{ NULL, NULL, NULL }"))
    out += "};"
    out ++= List("", "/* ---- how hard it is, as far as that follows from the log ---- */")
    val tuned = world.tunables.map(t => t.name)
    for f <- world.difficulty do
      val takes = tunesOf(f.adds)
      if takes.nonEmpty then
        out ++= List(
          "",
          "static const int " + g + "_" + f.tunable + "_takes[] = { " + takes.map(name => tuned.indexOf(name).toString).mkString(", ") +
            " }; /* " + takes.mkString(", ") + " */"
        )
    val follows = world.difficulty.zipWithIndex.map { case (f, i) =>
      val takes = tunesOf(f.adds)
      "{ " + tuned.indexOf(f.tunable).toString + ", offsetof(" + g + "_world, adds." + f.tunable + "), " + big + "_ADJUSTS + " + i.toString + ", " +
        f.least.toString + ", " + f.most.toString + ",\n\t  " + cText(followsSql(f)) + ",\n\t  " + takes.length.toString + ", " +
        (if takes.nonEmpty then g + "_" + f.tunable + "_takes" else "NULL") + " }"
    }
    out ++= List("", "static const slop_adjustment " + g + "_adjustments[] = {")
    out ++= listed(if follows.nonEmpty then follows else List("{ 0, 0, 0, 0, 0, NULL, 0, NULL }"))
    out += "};"
    // A file of a game is held to the machines as they are written here, and to what follows from its log, so that
    // nobody plays on with other ones.
    val machines = out.toList
    out.clear()
    out ++= top
    out ++= machines
    out ++= List(
      "",
      "const slop_game " + g + "_game = {",
      "\t" + cText(world.id) + ", " + cText(world.title) + ", " + cText(world.says) + ",",
      "\t" + world.ticksPerSecond.toString + ",",
      "\t" + world.width.toString + ", " + world.height.toString + ", " + world.cell.toString + ",",
      "\t" + g + "_sql,",
      "\t" + cText(digest(machines.mkString("\n"))) + ",",
      "\t" + big + "_KINDS, " + g + "_kinds,",
      "\t" + keys.length.toString + ", " + g + "_keys,",
      "\t" + tables.length.toString + ", " + g + "_tables, " + (if allBoxes.nonEmpty then world.components.length.toString else "-1") + ",",
      "\t" + world.tunables.length.toString + ", " + g + "_tunables,",
      "\t" + world.counts.length.toString + ", " + g + "_counts,",
      "\t" + world.looksEvery.toString + ", " + world.difficulty.length.toString + ", " + g + "_adjustments,",
      "\t" + world.outcomes.length.toString + ", " + g + "_outcomes,",
      "\tsizeof(" + g + "_world),",
      "\t" + (if world.playedBy.nonEmpty then world.playedBy else g + "_apply") + ", " + g + "_rules, " + g + "_broken, " + g + "_outcome, " + g + "_status",
      "};"
    )
    out.mkString("\n") + "\n"

  // ---- Idris: the boxes, and the rules about hits, as what the type checker holds them to

  /** A name as Idris writes it: swimmer_fin is swimmerFin. */
  def camel(name: String): String =
    val parts = name.split("_").toList.filter(part => part.nonEmpty)
    if parts.isEmpty then "" else parts.head + parts.tail.map(part => title(part)).mkString

  /** The hits that a condition asks about: the row that hits and the row that is hurt, of each. */
  def touches(e: Expr): List[(Row, Row)] = e match
    case Expr.Touch(hitter, hurt) => List((hitter, hurt))
    case Expr.And(parts) => parts.flatMap(part => touches(part))
    case Expr.Or(parts) => parts.flatMap(part => touches(part))
    case Expr.Not(inner) => touches(inner)
    case Expr.Exists(_, cond) => touches(cond)
    case Expr.Bin(_, left, right) => touches(left) ++ touches(right)
    case Expr.Cmp(_, left, right) => touches(left) ++ touches(right)
    case Expr.If(cond, yes, no) => touches(cond) ++ touches(yes) ++ touches(no)
    case _ => Nil

  /** Every hit that a rule is about: the rule, and the components of the row that hits and of the row that is hurt. */
  def hitRules(world: World): List[(Rule, Component, Component)] =
    world.rules.flatMap(r =>
      touches(r.when).map((hitter, hurt) =>
        (r, world.component(if hitter == Row.Mine then r.mine else r.its), world.component(if hurt == Row.Mine then r.mine else r.its))
      )
    )

  def idrisModule(world: World): String = title(camel(world.id)) + ".Boxes"

  /** What a box of a component is called in Idris: swimmerHurtSwimming. */
  def boxName(c: Component, kind: String, state: String): String = camel(c.name) + title(kind) + title(camel(state))

  /** What is proved of a rule about a hit, for a state of the one that hits and a state of the one that is hurt: its
    * name, how the hit box lies, and how the hurt box. There is something to prove where both lie inside what is seen,
    * or both around it.
    */
  def proofs(r: Rule, hitter: Component, hurt: Component): List[(String, String, String, Fitted, Fitted)] =
    for
      hs <- Boxes.statesOf(hitter)
      vs <- Boxes.statesOf(hurt)
      a <- Boxes.fitted(hitter, "hit", hs).toList
      b <- Boxes.fitted(hurt, "hurt", vs).toList
      if a.around == b.around
    yield (camel(r.name) + title(camel(hs)) + title(camel(vs)) + (if a.around then "IsGot" else "IsSeen"), hs, vs, a, b)

  /** What is seen of the rows of a component is called this in Idris: swimmerSeen. */
  def seenName(c: Component): String = camel(c.name) + "Seen"

  /** Every name that the Idris of a world defines, in its two modules, of which the second takes all of the first. */
  def idrisNames(world: World): List[String] =
    val boxes = Boxes.of(world).filter(b => b.kind != "body").map(b => boxName(world.component(b.component), b.kind, b.state))
    val rules = hitRules(world).flatMap(hit => (camel(hit._1.name) + "Rule") :: proofs(hit._1, hit._2, hit._3).map(proof => proof._1))
    val seen = world.components.filter(c => c.side.isDefined).map(c => seenName(c))
    List("cell", "grace", "standard") ++ boxes ++ rules ++ List("room", "meetings", "main") ++ seen

  def idris(world: World): String =
    val module = idrisModule(world)
    val grace = world.grace.toString
    val standard = "MkStandard " + grace + " " + world.hurtIn.toString + " " + world.hitIn.toString
    val out = ListBuffer[String]()
    out ++= List(
      "||| " + world.title + ": its boxes, and its rules about hits.",
      "|||",
      "||| SlopBlaster's schema wrote this from " + world.source + ". To change it, change that, and run \"make gen\".",
      "|||",
      "||| It does not compile if a box is not generous, or if a rule is about a hit that there cannot be: Slop.Hit says what",
      "||| that means, and what follows from it.",
      "module " + module,
      "",
      "import Slop.Hit",
      "",
      "%default total",
      "",
      "||| A cell has so many parts.",
      "public export",
      "cell : Nat",
      "cell = " + world.cell.toString,
      "",
      "||| A box that lies inside what is seen keeps so many of them away from its edges.",
      "public export",
      "grace : Nat",
      "grace = " + grace,
      "",
      "||| What " + world.title + " holds its boxes to, where they lie inside what is seen: " + grace + " parts away from every edge, and no",
      "||| more than one part in " + world.hurtIn.toString + " of what is seen where the player can be hurt, and one in " + world.hitIn.toString + " where what is against",
      "||| the player hits.",
      "public export",
      "standard : Standard",
      "standard = " + standard
    )
    def margins(f: Fitted): String = List(f.left, f.top, f.right, f.bottom).map(n => n.toString).mkString(" ")
    for c <- world.components do
      for side <- c.side do
        val body = Boxes.seenOf(world, c)
        for kind <- List("hit", "hurt") do
          val said = if kind == "hit" then c.hits else c.hurts
          if said.nonEmpty then
            for state <- Boxes.statesOf(c) do
              val name = boxName(c, kind, state)
              val box = Boxes.fitted(c, kind, state) match
                case Some(f) => (if f.around then "Grown " else "Shrunk ") + margins(f)
                case None => "NoBox"
              out ++= List(
                "",
                "||| " + c.name + (if state.nonEmpty then ", " + state else "") + ": " + (if kind == "hit" then "where it hits" else "where it can be hurt"),
                "public export",
                name + " : Box (" + standard + ") " + body.w.toString + " " + body.h.toString + " " + side.toString + " " + title(kind),
                name + " = " + box
              )
    for (r, hitter, hurt) <- hitRules(world) do
      val rule = camel(r.name)
      out ++= List(
        "",
        "||| " + r.name + ": " + r.says,
        "public export",
        rule + "Rule : HitRule",
        rule + "Rule = MkHitRule " + cText(r.name) + " " + hitter.side.map(side => side.toString).getOrElse("") + " " +
          hurt.side.map(side => side.toString).getOrElse("")
      )
      for (name, hs, vs, a, b) <- proofs(r, hitter, hurt) do
        val where = r.name + ", " + hitter.name + (if hs.nonEmpty then " " + hs else "") + " and " + hurt.name + (if vs.nonEmpty then " " + vs else "")
        val boxesTouch = "Touch (place " + module + "." + boxName(hitter, "hit", hs) + " hitter) (place " + module + "." +
          boxName(hurt, "hurt", vs) + " hurt)"
        val both = "(MkMargins " + margins(a) + ") (MkMargins " + margins(b) + ")"
        if a.around then
          out ++= List(
            "",
            "||| " + where + ": where what is seen of the two touches, the hit box and the hurt box do.",
            "export",
            name + " : (hitter, hurt : Part) -> Touch hitter hurt -> " + boxesTouch,
            name + " hitter hurt = noUnfairMiss " + both + " hitter hurt"
          )
        else
          out ++= List(
            "",
            "||| " + where + ": where the hit box and the hurt box touch, what is seen of the two does.",
            "export",
            name + " : (hitter, hurt : Part) -> " + boxesTouch + " -> Touch hitter hurt",
            name + " hitter hurt = noUnfairHit " + both + " hitter hurt"
          )
    out.mkString("\n") + "\n"

  def idrisMeetingsModule(world: World): String = title(camel(world.id)) + ".Meetings"

  /** How far from the corner of the plane a row is put in Idris, so that all of its boxes are on the plane, which has
    * nothing to the left of that corner or above it: whole cells, and one at least.
    */
  def idrisRoom(world: World): Long =
    var needed = 0L
    for c <- world.components do
      if c.side.isDefined then
        val body = Boxes.seenOf(world, c)
        val reach = (c.hits ++ c.hurts).filter(f => f.around)
        needed = List(needed, (0L :: reach.map(f => f.left)).max - body.x, (0L :: reach.map(f => f.top)).max - body.y).max
    val cell = world.cell.toLong
    cell * math.max(1L, (needed + cell - 1) / cell)

  /** What the boxes of a world come to when the game runs, for Idris to work out and to say: a module with a `main`. */
  def idrisMeetings(world: World): String =
    val boxes = idrisModule(world)
    val room = idrisRoom(world)
    val out = ListBuffer[String]()
    out ++= List(
      "||| " + world.title + ": what its boxes come to when the game runs.",
      "|||",
      "||| SlopBlaster's schema wrote this from " + world.source + ". To change it, change that, and run \"make gen\".",
      "|||",
      "||| For every rule about a hit, and every state of the row that hits and of the row that is hurt in which both have a",
      "||| box, it says how near the two rows have to be for the hit to count, where what is seen of them meets, and in how",
      "||| many cells of the grid the hit counts. Slop.Meet says how that is worked out. \"make test-idris\" builds this, runs it,",
      "||| and holds what it prints to what the file of a game says of its boxes as the game begins.",
      "module " + idrisMeetingsModule(world),
      "",
      "import Slop.Hit",
      "import Slop.Meet",
      "import " + boxes,
      "",
      "%default total",
      "",
      "||| No box of " + world.title + " reaches further beyond what is seen than this. So a row is put this far from the corner of the",
      "||| plane, to the right of it and below it, and all of its boxes are on the plane.",
      "room : Nat",
      "room = " + room.toString
    )
    for c <- world.components do
      if c.side.isDefined then
        val body = Boxes.seenOf(world, c)
        out ++= List(
          "",
          "||| What is seen of " + c.name + ", for a row that is there",
          seenName(c) + " : Part",
          seenName(c) + " = MkPart " + List(room + body.x, room + body.x + body.w, room + body.y, room + body.y + body.h).map(n => n.toString).mkString(" ")
        )
    val lines =
      for
        (r, hitter, hurt) <- hitRules(world)
        hs <- Boxes.statesOf(hitter)
        vs <- Boxes.statesOf(hurt)
        if Boxes.fitted(hitter, "hit", hs).isDefined && Boxes.fitted(hurt, "hurt", vs).isDefined
      yield "line " + List(r.name, hitter.name, hs, hurt.name, vs).map(t => cText(t)).mkString(" ") + "\n" +
        "      (meeting " + world.cell.toString + " (place " + boxes + "." + boxName(hitter, "hit", hs) + " " + seenName(hitter) + ") " +
        seenName(hitter) + "\n" +
        "        (place " + boxes + "." + boxName(hurt, "hurt", vs) + " " + seenName(hurt) + ") " + seenName(hurt) + ")"
    out ++= List(
      "",
      "||| A line for each of them, as the view \"meeting\" of a file has it: the rule, the row that hits and its state, the row",
      "||| that is hurt and its state, and then the numbers that Slop.Meet tells of.",
      "export",
      "meetings : List String"
    )
    if lines.nonEmpty then
      out += "meetings ="
      for (text, i) <- lines.zipWithIndex do out += (if i == 0 then "  [ " else "  , ") + text
      out += "  ]"
    else out += "meetings = []"
    out ++= List(
      "",
      "||| Says them, a line each. It takes nothing for that but what the Prelude has.",
      "main : IO ()",
      "main = traverse_ putStrLn meetings"
    )
    out.mkString("\n") + "\n"
