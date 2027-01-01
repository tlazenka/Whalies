package trial

import slop.*

/** A world for the tests, and no game. It has one of everything that a description can have: a row that somebody plays,
  * one that is a goal, a hazard, an enemy and a target, machines, rules, boxes, counts, and what follows from its log.
  *
  * tests/trial/gen is written from this by "make gen", and that is what the tests play.
  */
object Trial:

  // ---- what can be tuned, in the file of a game as well as here

  val SinkEvery: Tunable = Tunable("sink_every", 12, "ticks until a swimmer that does nothing is one cell deeper")
  val Breath: Tunable = Tunable("breath", 600, "ticks that a swimmer can stay away from the air")
  val DriftEvery: Tunable = Tunable("drift_every", 8, "ticks from one cell of a thorn's way to the next")
  val Hunger: Tunable = Tunable("hunger", 5, "food that a swimmer has to eat before it can get to the goal")
  val SnapEvery: Tunable = Tunable("snap_every", 100, "ticks that a trap snaps for, and then rests for")
  val Fright: Tunable = Tunable("fright", 200, "ticks of air that a nip costs a swimmer")
  val Ease: Tunable = Tunable("ease", 100, "ticks of air more that a swimmer has for each time that the game was gone back to")
  val Calm: Tunable = Tunable("calm", 50, "ticks of air less that a nip costs for each nip of the last minute")

  // ---- what there is. In a terminal the later ones are drawn over the earlier ones, and they hear the clock in this order.
  // What hits or can be hurt is on a side, and has its boxes in sixteenths of a cell from the edges of what is seen of
  // it, which is its cell: a swimmer can be hurt 6 inside that, which is a quarter of it across and down, and bites as far
  // as it is seen to reach. A thorn stings 4 inside, which is half of it, and food and the goal are got wherever
  // they are seen. A trap is against the swimmer and can be got back at: it nips 4 inside while it snaps, and while it
  // rests it is got 4 beyond what is seen of it to the left and to the right, which is from the cell on either side
  // of it. It is got no further up or down than it is seen: a box that reached that way as well would take in the
  // cells at its corners, and a swimmer that is only above a trap, or past its corner, has not got to it.

  val Air: Component = Component("air", "A cell at the surface, where a swimmer can breathe").at.shown('~')
  val Wall: Component = Component("wall", "A cell of rock, which nothing gets through").at.shown('#')
  val Food: Component = Component("food", "Something to eat").at
    .state("adrift", '*')
    .state("eaten", ' ', "Food # is eaten.")
    .target(hurt = List(around(0).in("adrift")))
  val Goal: Component = Component("goal", "Where the swimmer has to get to, once it has eaten").at
    .state("waiting", 'G')
    .state("reached", 'G', "The goal is reached.")
    .target(hurt = List(around(0).in("waiting")))
  val Thorn: Component = Component("thorn", "A thorn, which goes up and down, and stings").at
    .int("next", "the tick of its next move")
    .state("rising", 't')
    .state("sinking", 't')
    .hazard(hit = List(inside(4)))
  val Trap: Component = Component("trap", "A trap on its ledge, which snaps for a while, and then rests").at
    .int("next", "the tick in which it begins to rest, or to snap again", 100)
    .state("resting", 'w')
    .state("snapping", 'W')
    .state("nipping", 'W', "A trap nips the swimmer.")
    .state("gone", ' ', "A trap is gone.")
    .enemy(hit = List(inside(4).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))
  val Swimmer: Component = Component("swimmer", "The swimmer that somebody plays").at
    .int("air", "the tick of its last breath")
    .int("sink", "the tick in which it sinks by a cell, if nobody does anything", 12)
    .int("eaten", "so much food it has eaten", check = Some(my("eaten") >= 0))
    .state("swimming", 's')
    .state("stung", 'x', "A thorn stings the swimmer.")
    .state("drowned", 'x', "The swimmer has no air left.")
    .state("home", 's', "The swimmer is at the goal.")
    .player(hurt = List(inside(6).in("swimming")), hit = List(around(0).in("swimming")))

  // ---- what is sent to them: by whoever plays, and by the game itself

  val SwimLeft: Event = input("left", "Swim a cell to the left.", "left", "a", "h")
  val SwimRight: Event = input("right", "Swim a cell to the right.", "right", "d", "l")
  val SwimUp: Event = input("up", "Swim a cell up.", "up", "w", "k")
  val SwimDown: Event = input("down", "Swim a cell down.", "down", "s", "j")
  val Sting: Event = told("sting", "A thorn has got to a swimmer.")
  val Bite: Event = told("bite", "A swimmer has got to this food.")
  val Ate: Event = told("ate", "A swimmer has eaten.")
  val Welcome: Event = told("welcome", "A swimmer that has eaten enough is where the goal is.")
  val Reunite: Event = told("reunite", "The swimmer is there.")
  val Nip: Event = told("nip", "A trap has got to this swimmer.")
  val Nipped: Event = told("nipped", "This trap has got to a swimmer.")
  val Chase: Event = told("chase", "A swimmer has got to this trap.")

  // ---- what the guards ask

  /** A column of the row itself, and so many more. */
  private def moved(column: String, by: Long): Expr =
    if by > 0 then my(column) + by else if by < 0 then my(column) - (-by) else my(column)

  /** There is rock so many cells to the right of the row, and so many below it. */
  private def rock(dx: Long, dy: Long): Expr = some(Wall)(that("x") === moved("x", dx) && that("y") === moved("y", dy))

  /** There is such a row in the cell of the row itself. */
  private def here(component: Component, more: Expr*): Expr =
    val asked = more.toList ++ List(that("x") === my("x"), that("y") === my("y"))
    some(component)(all(asked*))

  private val atTheSurface: Expr = here(Air)
  private val later: Expr = now + the(SinkEvery)
  private val drifts: Expr = now + the(DriftEvery)
  private val itsTurn: Expr = now >= my("next")
  private val snaps: Expr = now + the(SnapEvery)
  private val noSwimmer: Expr = !here(Swimmer, thatIs("swimming"))
  private val sameCell: Expr = my("x") === its("x") && my("y") === its("y")

  // ---- the machines. A row takes the first line that fits.

  val machines: List[Transition] = List(
    // The swimmer: what somebody at the keys makes it do. A stroke up or down keeps it from sinking for a while.
    Swimmer.on(SwimLeft).from("swimming").when(!rock(-1, 0)).set("x" -> (my("x") - 1)),
    Swimmer.on(SwimRight).from("swimming").when(!rock(1, 0)).set("x" -> (my("x") + 1)),
    Swimmer.on(SwimUp).from("swimming").when(my("y") > 0 && !rock(0, -1)).set("y" -> (my("y") - 1), "sink" -> later),
    Swimmer.on(SwimDown).from("swimming").when(!rock(0, 1)).set("y" -> (my("y") + 1), "sink" -> later),
    // And what time does to it: it runs out of air, it sinks, and at the surface it breathes.
    Swimmer.on(Tick).from("swimming").when(!atTheSurface && now - my("air") > the(Breath)).to("drowned"),
    Swimmer.on(Tick).from("swimming").when(now >= my("sink") && !rock(0, 1) && !here(Thorn))
      .set("y" -> (my("y") + 1), "sink" -> later, "air" -> pick(atTheSurface, now, my("air"))),
    Swimmer.on(Tick).from("swimming").when(atTheSurface).set("air" -> now),
    Swimmer.on(Sting).from("swimming").to("stung"),
    Swimmer.on(Ate).from("swimming").set("eaten" -> (my("eaten") + 1)),
    Swimmer.on(Welcome).from("swimming").to("home"),
    // A nip is a fright, and costs the swimmer air.
    Swimmer.on(Nip).from("swimming").set("air" -> (my("air") - the(Fright))),
    Food.on(Bite).from("adrift").to("eaten"),
    Goal.on(Reunite).from("waiting").to("reached"),
    // A thorn goes up until there is rock, or the row under the surface, then down until there is rock, and so on.
    // It stays where a swimmer is, and a swimmer does not sink out of a thorn, so the two never pass through each other.
    Thorn.on(Tick).from("rising").when(itsTurn && noSwimmer && my("y") > 1 && !rock(0, -1))
      .set("y" -> (my("y") - 1), "next" -> drifts),
    Thorn.on(Tick).from("rising").when(itsTurn && noSwimmer).to("sinking").set("next" -> drifts),
    Thorn.on(Tick).from("sinking").when(itsTurn && noSwimmer && !rock(0, 1)).set("y" -> (my("y") + 1), "next" -> drifts),
    Thorn.on(Tick).from("sinking").when(itsTurn && noSwimmer).to("rising").set("next" -> drifts),
    // A trap snaps until it is its time, then rests until it is its time, and so on. One that has nipped holds on for
    // the rest of that time, and one that a swimmer gets to while it rests is gone for good.
    Trap.on(Tick).from("resting").when(itsTurn).to("snapping").set("next" -> snaps),
    Trap.on(Tick).from("snapping", "nipping").when(itsTurn).to("resting").set("next" -> snaps),
    Trap.on(Nipped).from("snapping").to("nipping"),
    Trap.on(Chase).from("resting").to("gone")
  )

  // ---- who hits whom: the hit box of the first and the hurt box of the second have something in common. The first is
  // mine, and the second its.

  val rules: List[Rule] = List(
    hits("sting", "A thorn gets to a swimmer.")(Thorn, Swimmer)(itIs("swimming"))(Sting.toIts),
    hits("eat", "A swimmer gets to food.")(Swimmer, Food)(iAm("swimming") && itIs("adrift"))(Bite.toIts, Ate.toMine),
    hits("welcome", "A swimmer that has eaten enough gets to the goal.")(Swimmer, Goal)(
      iAm("swimming") && itIs("waiting") && my("eaten") >= the(Hunger)
    )(Welcome.toMine, Reunite.toIts),
    hits("nip", "A trap gets to a swimmer.")(Trap, Swimmer)(iAm("snapping") && itIs("swimming"))(Nip.toIts, Nipped.toMine),
    hits("chase", "A swimmer gets to a trap.")(Swimmer, Trap)(iAm("swimming") && itIs("resting"))(Chase.toIts)
  )

  // ---- what the game counts of its log. The file of a game says it: SELECT name, value, says FROM tally.

  private val nips: Expr = often(Nip)

  val counts: List[Count] = List(
    Count("ticks", "Ticks that the game has been played for", now),
    Count("strokes", "Strokes that the swimmer has swum", often(SwimLeft, SwimRight, SwimUp, SwimDown)),
    Count("food", "Food that the swimmer has eaten", reached(Food, "eaten")),
    Count("nips", "Times that a trap has nipped the swimmer", nips),
    Count("traps", "Traps that the swimmer has chased off", reached(Trap, "gone")),
    Count("stings", "Times that a thorn has stung the swimmer", reached(Swimmer, "stung")),
    Count("back", "Times that the game was gone back to, and played on from there", goneBack)
  )

  // ---- how hard it is, as far as that follows from the log. The game adds to what is tuned, or takes from it, and
  // what somebody tunes by hand stays theirs. It is gentler with a swimmer that is in trouble: one that had to go back
  // has more air, up to half as much again, and a swimmer that was nipped pays less for the next nip, down to a quarter,
  // until a minute has passed. Whoever wants more of that, less, or none tunes `ease` and `calm`.

  val difficulty: List[Follows] = List(
    Breath.follows("A swimmer has more air for each time that the game was gone back to.")(the(Ease) * goneBack).between(0, 300),
    Fright.follows("A nip costs a swimmer less for each nip of the last minute.")(num(0) - the(Calm) * lately(1200)(nips)).between(-150, 0)
  )

  val world: World = World(
    id = "trial",
    title = "Trial",
    says = "A swimmer has to eat, to breathe, and to get to the goal.",
    source = "tests/trial/Trial.scala",
    ticksPerSecond = 20,
    cell = 16,
    grace = 2,
    // As small as in the shooters of Cave: the swimmer can be hurt in a quarter of what is seen of it, across and down,
    // and what is against it hits in half.
    hurtIn = 4,
    hitIn = 2,
    tunables = List(SinkEvery, Breath, DriftEvery, Hunger, SnapEvery, Fright, Ease, Calm),
    components = List(Air, Wall, Food, Goal, Thorn, Trap, Swimmer),
    events = List(SwimLeft, SwimRight, SwimUp, SwimDown, Sting, Bite, Ate, Welcome, Reunite, Nip, Nipped, Chase),
    machines = machines,
    rules = rules,
    never = List(
      never("swimmer_in_rock", "A swimmer is never in rock.")(Swimmer, Wall)(sameCell),
      never("thorn_in_rock", "Nor is a thorn.")(Thorn, Wall)(sameCell)
    ),
    outcomes = List(
      outcome("won", "The swimmer is at the goal.")(Swimmer, "home"),
      outcome("lost", "The swimmer is gone.")(Swimmer, "stung", "drowned")
    ),
    // Air in seconds, of which there are twenty ticks each.
    status = Status(Swimmer.name, List(Gauge("air", the(Breath) - (now - my("air")), 20), Gauge("food", my("eaten")))),
    // The trap is in the way: the first food is in a notch in the rock behind it, and a swimmer has to eat them all. It
    // begins by snapping, so whoever goes straight there waits beside it until it rests, or is nipped.
    level = Level(
      List(
        "#~~~~~~~~~~~~~~~~~~~~~~#",
        "#  s               #####",
        "#       ####      W*####",
        "####       #   #########",
        "#  *       #           #",
        "#      t   #    t      #",
        "#    #######           #",
        "#                 #    #",
        "#  *         T    # *  #",
        "#      ####       #    #",
        "#  G      #   *        #",
        "########################"
      ),
      Map(
        '#' -> List(place(Wall)),
        '~' -> List(place(Air)),
        '*' -> List(place(Food)),
        'G' -> List(place(Goal)),
        't' -> List(place(Thorn, "rising")),
        'T' -> List(place(Thorn, "sinking")),
        'W' -> List(place(Trap, "snapping")),
        's' -> List(place(Swimmer))
      )
    ),
    counts = counts,
    difficulty = difficulty,
    // Once a second.
    looksEvery = 20
  )
