package slop

/** What a game is, written down once: the rows of its world, the events that are sent to them, the state machines that
  * take the rows from state to state, the rules for rows that meet, where a row hits and where it can be hurt, what
  * can be tuned, what the game counts of its log, and what it adds to what is tuned because of that.
  *
  * All of it is data, and nothing here plays a game. The writers make a game's SQL and C of it (Write), and
  * what they write is what plays. So a transition is no function, but a description of one: its guard and what it sets
  * are expressions, which can be written out in any language. The numbers are whole numbers.
  *
  * A game can also be played by a function in C that somebody has written. Then there are no machines and no rules here,
  * only what the file and the log of the game have, and how it begins.
  *
  * A world is put together from plain values, so that a program can write one as well as somebody at a keyboard.
  */

/** Whose column an expression means: the row that an event is for, the other row of a rule, or the row that `some`
  * looks for.
  */
enum Row:
  case Mine, Its, That

/** What a guard asks, and what a column is set to. */
enum Expr:
  case Num(value: Long)
  /** What the game goes by for a tunable at the moment: what it is tuned to, and what the game adds to that because
    * of its log, if it adds to it.
    */
  case Tune(name: String)
  /** The tick that is being played. */
  case Now
  /** What the event carries: 0 for its a, 1 for its b. */
  case Arg(index: Int)
  case Col(row: Row, column: String)
  /** The row is in one of these states. */
  case Is(row: Row, states: List[String])
  /** + - * */
  case Bin(op: String, left: Expr, right: Expr)
  /** == != < <= > >= */
  case Cmp(op: String, left: Expr, right: Expr)
  case And(parts: List[Expr])
  case Or(parts: List[Expr])
  case Not(inner: Expr)
  case If(cond: Expr, yes: Expr, no: Expr)
  /** There is a row of this component for which the condition holds. In it, `That` is that row. */
  case Exists(component: String, cond: Expr)
  /** The hit box of one row and the hurt box of another have something in common. */
  case Touch(hitter: Row, hurt: Row)
  /** How many lines of the log are of one of these kinds: of all of it, or of its last so many ticks, if `within` is
    * more than none. Only what a game counts, and what follows from that, asks the log.
    */
  case Counted(kinds: List[String], within: Long)
  /** How often the game has been gone back to, and played on from there. */
  case GoneBack

  def +(right: Expr): Expr = Expr.Bin("+", this, right)
  def +(right: Long): Expr = Expr.Bin("+", this, Expr.Num(right))
  def -(right: Expr): Expr = Expr.Bin("-", this, right)
  def -(right: Long): Expr = Expr.Bin("-", this, Expr.Num(right))
  def *(right: Expr): Expr = Expr.Bin("*", this, right)
  def *(right: Long): Expr = Expr.Bin("*", this, Expr.Num(right))
  def ===(right: Expr): Expr = Expr.Cmp("==", this, right)
  def ===(right: Long): Expr = Expr.Cmp("==", this, Expr.Num(right))
  def =!=(right: Expr): Expr = Expr.Cmp("!=", this, right)
  def =!=(right: Long): Expr = Expr.Cmp("!=", this, Expr.Num(right))
  def <(right: Expr): Expr = Expr.Cmp("<", this, right)
  def <(right: Long): Expr = Expr.Cmp("<", this, Expr.Num(right))
  def <=(right: Expr): Expr = Expr.Cmp("<=", this, right)
  def <=(right: Long): Expr = Expr.Cmp("<=", this, Expr.Num(right))
  def >(right: Expr): Expr = Expr.Cmp(">", this, right)
  def >(right: Long): Expr = Expr.Cmp(">", this, Expr.Num(right))
  def >=(right: Expr): Expr = Expr.Cmp(">=", this, right)
  def >=(right: Long): Expr = Expr.Cmp(">=", this, Expr.Num(right))
  def &&(right: Expr): Expr = all(this, right)
  def ||(right: Expr): Expr = any(this, right)
  def unary_! : Expr = Expr.Not(this)

/** All of these hold. An `and` among them is taken apart, so that there is one list. */
def all(parts: Expr*): Expr = Expr.And(parts.toList.flatMap {
  case Expr.And(inner) => inner
  case other => List(other)
})

/** One of these holds. */
def any(parts: Expr*): Expr = Expr.Or(parts.toList.flatMap {
  case Expr.Or(inner) => inner
  case other => List(other)
})

def num(value: Long): Expr = Expr.Num(value)
val now: Expr = Expr.Now
def arg(index: Int): Expr = Expr.Arg(index)
def my(column: String): Expr = Expr.Col(Row.Mine, column)
def its(column: String): Expr = Expr.Col(Row.Its, column)
def that(column: String): Expr = Expr.Col(Row.That, column)
def iAm(states: String*): Expr = Expr.Is(Row.Mine, states.toList)
def itIs(states: String*): Expr = Expr.Is(Row.Its, states.toList)
def thatIs(states: String*): Expr = Expr.Is(Row.That, states.toList)
def the(tunable: Tunable): Expr = Expr.Tune(tunable.name)
def some(component: Component)(cond: Expr): Expr = Expr.Exists(component.name, cond)
def pick(cond: Expr, yes: Expr, no: Expr): Expr = Expr.If(cond, yes, no)

/** How often the log has one of these: something that was sent, or that the game told itself. */
def often(events: Event*): Expr = Expr.Counted(events.toList.map(e => e.name), 0L)

/** How often a row of a component has got to one of these states, whoever made it so. */
def reached(component: Component, states: String*): Expr =
  Expr.Counted(states.toList.map(s => component.name + "." + s), 0L)

/** The same count, of the last so many ticks only: `lately(1200)(often(Nip))`. It takes what `often` or `reached`
  * gives. Of anything else it makes a count of no lines, which the check refuses.
  */
def lately(ticks: Long)(counted: Expr): Expr = counted match
  case Expr.Counted(kinds, _) => Expr.Counted(kinds, ticks)
  case _ => Expr.Counted(Nil, ticks)

/** How often the game has been gone back to, and played on from there. */
val goneBack: Expr = Expr.GoneBack

/** My hit box and its hurt box have something in common: I hit it. */
val iHitIt: Expr = Expr.Touch(Row.Mine, Row.Its)

/** Its hit box and my hurt box have something in common: it hits me. */
val itHitsMe: Expr = Expr.Touch(Row.Its, Row.Mine)

/** A number that can be changed in the file of a game, without building the game again. */
final case class Tunable(name: String, value: Long, says: String):
  /** The game adds to it, or takes from it, because of what its log says: `Breath.follows("A swimmer has more air for each
    * time that the game was gone back to.")(the(Ease) * goneBack).between(0, 300)`.
    */
  def follows(says: String)(adds: Expr): Follows = Follows(name, says, adds, 0L, 0L)

/** Something that a game counts of its log: a number that the file of a game says, as far as it has been played. What
  * is counted is written with the events and the states of the game, so a count of something that there is not is found
  * before anything is written.
  */
final case class Count(name: String, says: String, value: Expr)

/** What the game adds to something that can be tuned, because of what its log says: no less than `least` and no more
  * than `most`, and nothing as long as nothing has happened. The game's own code goes by what is tuned and this
  * together, so what somebody tunes by hand stays theirs. `says` is the rule, as a sentence.
  */
final case class Follows(tunable: String, says: String, adds: Expr, least: Long, most: Long):
  def between(least: Long, most: Long): Follows = copy(least = least, most = most)

/** A column of a component: a whole number. `check` is what has to hold for it in every row. */
final case class Column(name: String, start: Long, says: String, check: Option[Expr])

/** A state of a component's machine. `glyph` is how a row in it looks in a terminal, where a blank is not drawn, and
  * `story` the sentence for the moment in which a row gets there, with # for the number of the row; empty for none.
  */
final case class State(name: String, glyph: Char, story: String)

/** On which side a kind of row is, as far as hitting goes: what somebody plays, what is against that and can be hit
  * back, what is against it and cannot, and what the player is after.
  */
enum Side:
  case Player, Enemy, Hazard, Target

/** A box, in parts of a cell: so wide and so high, and so far to the right of and below the upper left corner of the
  * cell that its row is in.
  */
final case class Box(x: Long, y: Long, w: Long, h: Long)

/** A box that lies inside what is seen of its row, by how far it is from each edge. Where the player can be hurt is such
  * a box, and where what is against the player hits: nobody is hit by what does not seem to touch them. How small it
  * has to be as well is for the world to say, with `hurtIn` and `hitIn`. `in` says in which states the box is there;
  * it is there in all of them if none is named.
  */
final case class Inside(left: Long, top: Long, right: Long, bottom: Long, states: List[String] = Nil):
  def in(states: String*): Inside = copy(states = states.toList)

/** A box that lies around what is seen of its row, by how far it is beyond each edge. Where the player hits is such a
  * box, and where the others can be hurt: nobody misses what they seem to have got.
  */
final case class Around(left: Long, top: Long, right: Long, bottom: Long, states: List[String] = Nil):
  def in(states: String*): Around = copy(states = states.toList)

def inside(by: Long): Inside = Inside(by, by, by, by)
def inside(left: Long, top: Long, right: Long, bottom: Long): Inside = Inside(left, top, right, bottom)
def around(by: Long): Around = Around(by, by, by, by)
def around(left: Long, top: Long, right: Long, bottom: Long): Around = Around(left, top, right, bottom)

/** Either of the two, for those who write a world out. */
final case class Fitted(around: Boolean, left: Long, top: Long, right: Long, bottom: Long, states: List[String])

/** A kind of row, and a table of the file. With states it has a machine, and rows begin in the first of them.
  *
  * One that hits or can be hurt is on a side, and the side says how its boxes lie: `player`, `enemy`, `hazard` and
  * `target` take boxes of the kind that is generous there, and no other. So a hazard that hits beyond what is seen of
  * it, or one that can be hurt, does not compile.
  */
final case class Component(
    name: String,
    says: String,
    columns: List[Column] = Nil,
    states: List[State] = Nil,
    glyph: Char = ' ',
    side: Option[Side] = None,
    seen: Option[Box] = None,
    hits: List[Fitted] = Nil,
    hurts: List[Fitted] = Nil
):
  /** It is somewhere: x and y, in cells from the upper left. */
  def at: Component =
    copy(columns = columns ++ List(Column("x", 0, "cells from the left", None), Column("y", 0, "cells from the top", None)))
  def int(name: String, says: String, start: Long = 0, check: Option[Expr] = None): Component =
    copy(columns = columns :+ Column(name, start, says, check))
  def state(name: String, glyph: Char, story: String = ""): Component = copy(states = states :+ State(name, glyph, story))

  /** How its rows look in a terminal, if it has no states. */
  def shown(glyph: Char): Component = copy(glyph = glyph)

  /** A transition of its machine, to be said more about: `Swimmer.on(Sting).from("swimming").to("stung")`. */
  def on(event: Event): Transition = Transition(this.name, event.name)

  /** What is seen of a row, if that is not the whole of its cell. Its boxes are measured from the edges of this. */
  def seenAs(x: Long, y: Long, w: Long, h: Long): Component = copy(seen = Some(Box(x, y, w, h)))

  /** It is what somebody plays: it can be hurt inside what is seen of it, and hits around that. */
  def player(hurt: List[Inside] = Nil, hit: List[Around] = Nil): Component =
    copy(
      side = Some(Side.Player),
      hurts = hurt.map(b => Fitted(false, b.left, b.top, b.right, b.bottom, b.states)),
      hits = hit.map(b => Fitted(true, b.left, b.top, b.right, b.bottom, b.states))
    )

  /** It is against the player, and can be hit back: it hits inside what is seen of it, and can be hurt around that. */
  def enemy(hit: List[Inside] = Nil, hurt: List[Around] = Nil): Component =
    copy(
      side = Some(Side.Enemy),
      hits = hit.map(b => Fitted(false, b.left, b.top, b.right, b.bottom, b.states)),
      hurts = hurt.map(b => Fitted(true, b.left, b.top, b.right, b.bottom, b.states))
    )

  /** It is against the player, and cannot be hurt: it hits inside what is seen of it. */
  def hazard(hit: List[Inside]): Component =
    copy(side = Some(Side.Hazard), hits = hit.map(b => Fitted(false, b.left, b.top, b.right, b.bottom, b.states)))

  /** It is what the player is after, and does not hit: it can be got around what is seen of it. */
  def target(hurt: List[Around]): Component =
    copy(side = Some(Side.Target), hurts = hurt.map(b => Fitted(true, b.left, b.top, b.right, b.bottom, b.states)))

/** Where an event comes from: the clock, somebody who plays, or the game itself. */
enum Source:
  case Clock, Input, Game

/** Something that is sent to the rows. `keys` are what sends an input in a terminal: "left", "right", "up", "down",
  * "space", "enter", or a character.
  */
final case class Event(name: String, source: Source, says: String, keys: List[String] = Nil)

/** The clock. Every row that listens hears it once in every tick, and the log does not have it. */
val Tick: Event = Event("tick", Source.Clock, "A tick of the clock.")

def input(name: String, says: String, keys: String*): Event = Event(name, Source.Input, says, keys.toList)
def told(name: String, says: String): Event = Event(name, Source.Game, says)

/** Whom the game tells something: the row itself, the other row of a rule, or every row that listens. */
enum To:
  case Mine, Its, All

final case class Emit(event: String, to: To)

extension (event: Event)
  def toMine: Emit = Emit(event.name, To.Mine)
  def toIts: Emit = Emit(event.name, To.Its)
  def toAll: Emit = Emit(event.name, To.All)

/** A line of a machine: a row of `component` that is in one of `states` (or in any, if there are none) and hears `on`
  * while `guard` holds gets to `next` (or stays), with its columns set, and tells the game what `emits` say.
  *
  * A row takes the first line that fits, in the order in which they are written, and what a line sets is worked out from
  * the row as it was before.
  */
final case class Transition(
    component: String,
    on: String,
    states: List[String] = Nil,
    guard: Option[Expr] = None,
    next: Option[String] = None,
    sets: List[(String, Expr)] = Nil,
    emits: List[Emit] = Nil
):
  def from(names: String*): Transition = copy(states = names.toList)
  def when(cond: Expr): Transition = copy(guard = Some(cond))
  def to(state: String): Transition = copy(next = Some(state))
  def set(pairs: (String, Expr)*): Transition = copy(sets = sets ++ pairs.toList)
  def tell(event: Event): Transition = copy(emits = emits :+ Emit(event.name, To.Mine))
  def tellAll(event: Event): Transition = copy(emits = emits :+ Emit(event.name, To.All))

/** What rows that meet tell each other: for every row of `mine` and every row of `its` for which `when` holds. The
  * rules are looked at after every event that was sent, and after the clock.
  */
final case class Rule(name: String, says: String, mine: String, its: String, when: Expr, emits: List[Emit])

def rule(name: String, says: String)(mine: Component, its: Component)(when: Expr)(emits: Emit*): Rule =
  Rule(name, says, mine.name, its.name, when, emits.toList)

/** A rule about a hit: for every row of `hitter` and every row of `hurt` whose hit box and hurt box have something in
  * common while `when` holds. In `when`, and in what is told, the one that hits is mine and the one that is hurt is its.
  */
def hits(name: String, says: String)(hitter: Component, hurt: Component)(when: Expr)(emits: Emit*): Rule =
  Rule(name, says, hitter.name, hurt.name, all(when, iHitIt), emits.toList)

/** What must never be so, for any row of `mine` and any row of `its`. */
final case class Never(name: String, says: String, mine: String, its: String, when: Expr)

def never(name: String, says: String)(mine: Component, its: Component)(when: Expr): Never =
  Never(name, says, mine.name, its.name, when)

/** How a game can end: a row of the component is in one of these states. The first outcome that is so counts. */
final case class Outcome(name: String, says: String, component: String, states: List[String])

def outcome(name: String, says: String)(component: Component, states: String*): Outcome =
  Outcome(name, says, component.name, states.toList)

/** A number that a player sees at a glance: `value`, divided by `per`. */
final case class Gauge(label: String, value: Expr, per: Long = 1)

/** The gauges are about the first row of this component. */
final case class Status(component: String, gauges: List[Gauge])

/** What a character of the level's map puts into the world: a row of this component at that place. */
final case class Place(component: String, state: Option[String] = None, sets: List[(String, Long)] = Nil)

def place(component: Component): Place = Place(component.name)
def place(component: Component, state: String): Place = Place(component.name, Some(state))

/** The world as it begins: a map, a line for each row of cells, and what its characters stand for. A blank is nothing. */
final case class Level(rows: List[String], legend: Map[Char, List[Place]])

final case class World(
    id: String,
    title: String,
    says: String,
    /** Where this is written down, for those who read what was written from it. */
    source: String,
    ticksPerSecond: Int,
    /** A cell has so many parts, which is what boxes are measured in. */
    cell: Int,
    /** A box that lies inside what is seen keeps so many of them away from its edges: at least one. */
    grace: Int,
    /** Where the player can be hurt is no more than one part in so many of what is seen of it, across and down. With 1
      * it can be all that the edges leave of it, and the shooters of Cave, whose ships can be hurt in a few pixels,
      * are what a larger number is after.
      */
    hurtIn: Int,
    /** Where what is against the player hits is no more than one part in so many of what is seen of it. */
    hitIn: Int,
    tunables: List[Tunable],
    /** Those that are drawn first come first, and those that hear an event first. */
    components: List[Component],
    events: List[Event],
    machines: List[Transition],
    rules: List[Rule],
    never: List[Never],
    outcomes: List[Outcome],
    status: Status,
    level: Level,
    /** What the game counts of its log, in the order in which the file of a game says it. */
    counts: List[Count] = Nil,
    /** What the game adds to what can be tuned because of its log: how hard it is, as far as that follows from how it
      * has gone. In the order in which the game looks at them.
      */
    difficulty: List[Follows] = Nil,
    /** It looks at its log once in so many ticks, before the tick is played. */
    looksEvery: Int = 0,
    /** The function in C that plays the game, in place of machines and rules. It hears of everything that is sent, and of
      * the clock, and changes the rows.
      */
    playedBy: String = ""
):
  def component(name: String): Component =
    components.find(c => c.name == name).getOrElse(throw IllegalArgumentException(id + " has no component " + name))
  def width: Int = level.rows.headOption.map(row => row.length).getOrElse(0)
  def height: Int = level.rows.length

/** A row of the world as it begins. */
final case class Seeded(id: Long, state: Option[String], values: List[(String, Long)])

object Seed:
  /** The rows that the level puts into every component, in the order in which the map is read. */
  def of(world: World): Map[String, Vector[Seeded]] =
    val rows = scala.collection.mutable.Map[String, Vector[Seeded]]()
    for c <- world.components do rows(c.name) = Vector()
    for y <- world.level.rows.indices do
      val line = world.level.rows(y)
      for x <- 0 until line.length do
        val ch = line.charAt(x)
        if ch != ' ' then
          for place <- world.level.legend.getOrElse(ch, Nil) do
            val c = world.component(place.component)
            val state = if c.states.isEmpty then None else Some(place.state.getOrElse(c.states.head.name))
            val values = c.columns.map { column =>
              val placed = place.sets.find(pair => pair._1 == column.name).map(pair => pair._2)
              val value =
                if column.name == "x" then x.toLong
                else if column.name == "y" then y.toLong
                else column.start
              (column.name, placed.getOrElse(value))
            }
            rows(c.name) = rows(c.name) :+ Seeded(rows(c.name).length + 1L, state, values)
    rows.toMap

/** A row of the table of boxes: what is seen of the rows of a component, or where they hit or can be hurt in a state. */
final case class BoxRow(id: Long, component: String, state: String, kind: String, side: String, x: Long, y: Long, w: Long, h: Long)

object Boxes:
  private def orNothing(n: Long): Long = if n > 0 then n else 0L

  /** Where a box is that lies inside or around what is seen, by how far it is from its edges. */
  def placed(f: Fitted, body: Box): Box =
    if f.around then Box(body.x - f.left, body.y - f.top, body.w + f.left + f.right, body.h + f.top + f.bottom)
    else Box(body.x + f.left, body.y + f.top, orNothing(body.w - f.left - f.right), orNothing(body.h - f.top - f.bottom))

  /** How a component's box of a kind lies in a state, if it has one there: the first that is said to be there. */
  def fitted(c: Component, kind: String, state: String): Option[Fitted] =
    (if kind == "hit" then c.hits else c.hurts).find(f => f.states.isEmpty || f.states.contains(state))

  /** The states that a component has a box for: one that is called nothing, if it has no states. */
  def statesOf(c: Component): List[String] = if c.states.isEmpty then List("") else c.states.map(s => s.name)

  /** What is seen of the rows of a component: the whole of their cell, if nothing else is said. */
  def seenOf(world: World, c: Component): Box = c.seen.getOrElse(Box(0L, 0L, world.cell.toLong, world.cell.toLong))

  /** Every box as a row of its table, in the order of their ids. A component has what is seen of it, and then for each
    * of its states where it hits and where it can be hurt, if it does and can at all.
    */
  def of(world: World): List[BoxRow] =
    val out = scala.collection.mutable.ListBuffer[BoxRow]()
    for c <- world.components do
      for side <- c.side do
        val body = seenOf(world, c)
        val on = side.toString.toLowerCase(java.util.Locale.ROOT)
        out += BoxRow(out.length + 1L, c.name, "", "body", on, body.x, body.y, body.w, body.h)
        for kind <- List("hit", "hurt") do
          val said = if kind == "hit" then c.hits else c.hurts
          if said.nonEmpty then
            for state <- statesOf(c) do
              val box = fitted(c, kind, state).map(f => placed(f, body)).getOrElse(Box(0L, 0L, 0L, 0L))
              out += BoxRow(out.length + 1L, c.name, state, kind, on, box.x, box.y, box.w, box.h)
    out.toList

  /** Where the table of boxes has a component's first box of a kind, counted from 0. */
  def first(world: World, component: String, kind: String): Option[Long] =
    of(world).find(b => b.component == component && b.kind == kind).map(b => b.id - 1)
