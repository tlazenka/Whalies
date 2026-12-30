package games.lagoon

import slop.*

/** Lagoon. A gray whale calf has to eat, to breathe, and to find its mother, in a lagoon with rock, jellyfish, and a
  * crab.
  *
  * It is all of the game: its rows, what they do, the level, what it counts of its log, and how hard it is because of
  * that. games/lagoon/gen is written from this by "make gen", and that is what plays.
  */
object Lagoon:

  // ---- what can be tuned, in the file of a game as well as here

  val SinkEvery: Tunable = Tunable("sink_every", 12, "ticks until a calf that does nothing is one cell deeper")
  val Breath: Tunable = Tunable("breath", 600, "ticks that a calf can stay away from the air")
  val DriftEvery: Tunable = Tunable("drift_every", 8, "ticks from one cell of a jellyfish's way to the next")
  val Hunger: Tunable = Tunable("hunger", 5, "krill that a calf has to eat before its mother takes it along")
  val SnapEvery: Tunable = Tunable("snap_every", 100, "ticks that a crab snaps for, and then rests for")
  val Fright: Tunable = Tunable("fright", 200, "ticks of air that a nip costs a calf")
  val Ease: Tunable = Tunable("ease", 100, "ticks of air more that a calf has for each time that the game was gone back to")
  val Calm: Tunable = Tunable("calm", 50, "ticks of air less that a nip costs for each nip of the last minute")

  // ---- what there is. In a terminal the later ones are drawn over the earlier ones, and they hear the clock in this order.
  // What hits or can be hurt is on a side, and has its boxes in sixteenths of a cell from the edges of what is seen of
  // it, which is its cell: a calf can be hurt 6 inside that, which is a quarter of it across and down, and bites as far
  // as it is seen to reach. A jellyfish stings 4 inside, which is half of it, and krill and the mother are got wherever
  // they are seen. A crab is against the calf and can be got back at: it nips 4 inside while it snaps, and while it
  // rests it is got 4 beyond what is seen of it to the left and to the right, which is from the cell on either side
  // of it. It is got no further up or down than it is seen: a box that reached that way as well would take in the
  // cells at its corners, and a calf that is only above a crab, or past its corner, has not got to it.

  val Air: Component = Component("air", "A cell at the surface, where a calf can breathe").at.shown('~')
  val Wall: Component = Component("wall", "A cell of rock, which nothing gets through").at.shown('#')
  val Krill: Component = Component("krill", "Something to eat").at
    .state("adrift", '*')
    .state("eaten", ' ', "Krill # is eaten.")
    .target(hurt = List(around(0).in("adrift")))
  val Mother: Component = Component("mother", "Where the calf has to get to, once it has eaten").at
    .state("waiting", 'M')
    .state("together", 'M', "The mother has her calf back.")
    .target(hurt = List(around(0).in("waiting")))
  val Jelly: Component = Component("jelly", "A jellyfish, which goes up and down, and stings").at
    .int("next", "the tick of its next move")
    .state("rising", 'j')
    .state("sinking", 'j')
    .hazard(hit = List(inside(4)))
  val Crab: Component = Component("crab", "A crab on its ledge, which snaps for a while, and then rests").at
    .int("next", "the tick in which it begins to rest, or to snap again", 100)
    .state("resting", 'y')
    .state("snapping", 'Y')
    .state("nipping", 'Y', "A crab nips the calf.")
    .state("gone", ' ', "A crab scuttles off.")
    .enemy(hit = List(inside(4).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))
  val Calf: Component = Component("calf", "The gray whale calf that somebody plays").at
    .int("air", "the tick of its last breath")
    .int("sink", "the tick in which it sinks by a cell, if nobody does anything", 12)
    .int("eaten", "so much krill it has eaten", check = Some(my("eaten") >= 0))
    .state("swimming", 'c')
    .state("stung", 'x', "A jellyfish stings the calf.")
    .state("drowned", 'x', "The calf has no air left.")
    .state("home", 'c', "The calf is with its mother.")
    .player(hurt = List(inside(6).in("swimming")), hit = List(around(0).in("swimming")))

  // ---- what is sent to them: by whoever plays, and by the game itself

  val SwimLeft: Event = input("left", "Swim a cell to the left.", "left", "a", "h")
  val SwimRight: Event = input("right", "Swim a cell to the right.", "right", "d", "l")
  val SwimUp: Event = input("up", "Swim a cell up.", "up", "w", "k")
  val SwimDown: Event = input("down", "Swim a cell down.", "down", "s", "j")
  val Sting: Event = told("sting", "A jellyfish has got to a calf.")
  val Bite: Event = told("bite", "A calf has got to this krill.")
  val Ate: Event = told("ate", "A calf has eaten.")
  val Welcome: Event = told("welcome", "A calf that has eaten enough is where its mother is.")
  val Reunite: Event = told("reunite", "Her calf is back.")
  val Nip: Event = told("nip", "A crab has got to this calf.")
  val Nipped: Event = told("nipped", "This crab has got to a calf.")
  val Chase: Event = told("chase", "A calf has got to this crab.")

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
  private val noCalf: Expr = !here(Calf, thatIs("swimming"))
  private val sameCell: Expr = my("x") === its("x") && my("y") === its("y")

  // ---- the machines. A row takes the first line that fits.

  val machines: List[Transition] = List(
    // The calf: what somebody at the keys makes it do. A stroke up or down keeps it from sinking for a while.
    Calf.on(SwimLeft).from("swimming").when(!rock(-1, 0)).set("x" -> (my("x") - 1)),
    Calf.on(SwimRight).from("swimming").when(!rock(1, 0)).set("x" -> (my("x") + 1)),
    Calf.on(SwimUp).from("swimming").when(my("y") > 0 && !rock(0, -1)).set("y" -> (my("y") - 1), "sink" -> later),
    Calf.on(SwimDown).from("swimming").when(!rock(0, 1)).set("y" -> (my("y") + 1), "sink" -> later),
    // And what time does to it: it runs out of air, it sinks, and at the surface it breathes.
    Calf.on(Tick).from("swimming").when(!atTheSurface && now - my("air") > the(Breath)).to("drowned"),
    Calf.on(Tick).from("swimming").when(now >= my("sink") && !rock(0, 1) && !here(Jelly))
      .set("y" -> (my("y") + 1), "sink" -> later, "air" -> pick(atTheSurface, now, my("air"))),
    Calf.on(Tick).from("swimming").when(atTheSurface).set("air" -> now),
    Calf.on(Sting).from("swimming").to("stung"),
    Calf.on(Ate).from("swimming").set("eaten" -> (my("eaten") + 1)),
    Calf.on(Welcome).from("swimming").to("home"),
    // A nip is a fright, and costs the calf air.
    Calf.on(Nip).from("swimming").set("air" -> (my("air") - the(Fright))),
    Krill.on(Bite).from("adrift").to("eaten"),
    Mother.on(Reunite).from("waiting").to("together"),
    // A jellyfish goes up until there is rock, or the row under the surface, then down until there is rock, and so on.
    // It stays where a calf is, and a calf does not sink out of a jellyfish, so the two never pass through each other.
    Jelly.on(Tick).from("rising").when(itsTurn && noCalf && my("y") > 1 && !rock(0, -1))
      .set("y" -> (my("y") - 1), "next" -> drifts),
    Jelly.on(Tick).from("rising").when(itsTurn && noCalf).to("sinking").set("next" -> drifts),
    Jelly.on(Tick).from("sinking").when(itsTurn && noCalf && !rock(0, 1)).set("y" -> (my("y") + 1), "next" -> drifts),
    Jelly.on(Tick).from("sinking").when(itsTurn && noCalf).to("rising").set("next" -> drifts),
    // A crab snaps until it is its time, then rests until it is its time, and so on. One that has nipped holds on for
    // the rest of that time, and one that a calf gets to while it rests is gone for good.
    Crab.on(Tick).from("resting").when(itsTurn).to("snapping").set("next" -> snaps),
    Crab.on(Tick).from("snapping", "nipping").when(itsTurn).to("resting").set("next" -> snaps),
    Crab.on(Nipped).from("snapping").to("nipping"),
    Crab.on(Chase).from("resting").to("gone")
  )

  // ---- who hits whom: the hit box of the first and the hurt box of the second have something in common. The first is
  // mine, and the second its.

  val rules: List[Rule] = List(
    hits("sting", "A jellyfish gets to a calf.")(Jelly, Calf)(itIs("swimming"))(Sting.toIts),
    hits("eat", "A calf gets to krill.")(Calf, Krill)(iAm("swimming") && itIs("adrift"))(Bite.toIts, Ate.toMine),
    hits("welcome", "A calf that has eaten enough gets to its mother.")(Calf, Mother)(
      iAm("swimming") && itIs("waiting") && my("eaten") >= the(Hunger)
    )(Welcome.toMine, Reunite.toIts),
    hits("nip", "A crab gets to a calf.")(Crab, Calf)(iAm("snapping") && itIs("swimming"))(Nip.toIts, Nipped.toMine),
    hits("chase", "A calf gets to a crab.")(Calf, Crab)(iAm("swimming") && itIs("resting"))(Chase.toIts)
  )

  // ---- what the game counts of its log. The file of a game says it: SELECT name, value, says FROM tally.

  private val nips: Expr = often(Nip)

  val counts: List[Count] = List(
    Count("ticks", "Ticks that the game has been played for", now),
    Count("strokes", "Strokes that the calf has swum", often(SwimLeft, SwimRight, SwimUp, SwimDown)),
    Count("krill", "Krill that the calf has eaten", reached(Krill, "eaten")),
    Count("nips", "Times that a crab has nipped the calf", nips),
    Count("crabs", "Crabs that the calf has chased off", reached(Crab, "gone")),
    Count("stings", "Times that a jellyfish has stung the calf", reached(Calf, "stung")),
    Count("back", "Times that the game was gone back to, and played on from there", goneBack)
  )

  // ---- how hard it is, as far as that follows from the log. The game adds to what is tuned, or takes from it, and
  // what somebody tunes by hand stays theirs. It is gentler with a calf that is in trouble: one that had to go back
  // has more air, up to half as much again, and a calf that was nipped pays less for the next nip, down to a quarter,
  // until a minute has passed. Whoever wants more of that, less, or none tunes `ease` and `calm`.

  val difficulty: List[Follows] = List(
    Breath.follows("A calf has more air for each time that the game was gone back to.")(the(Ease) * goneBack).between(0, 300),
    Fright.follows("A nip costs a calf less for each nip of the last minute.")(num(0) - the(Calm) * lately(1200)(nips)).between(-150, 0)
  )

  val world: World = World(
    id = "lagoon",
    title = "Lagoon",
    says = "A gray whale calf has to eat, to breathe, and to find its mother.",
    source = "games/lagoon/Lagoon.scala",
    ticksPerSecond = 20,
    cell = 16,
    grace = 2,
    // As small as in the shooters of Cave: the calf can be hurt in a quarter of what is seen of it, across and down,
    // and what is against it hits in half.
    hurtIn = 4,
    hitIn = 2,
    tunables = List(SinkEvery, Breath, DriftEvery, Hunger, SnapEvery, Fright, Ease, Calm),
    components = List(Air, Wall, Krill, Mother, Jelly, Crab, Calf),
    events = List(SwimLeft, SwimRight, SwimUp, SwimDown, Sting, Bite, Ate, Welcome, Reunite, Nip, Nipped, Chase),
    machines = machines,
    rules = rules,
    never = List(
      never("calf_in_rock", "A calf is never in rock.")(Calf, Wall)(sameCell),
      never("jelly_in_rock", "Nor is a jellyfish.")(Jelly, Wall)(sameCell)
    ),
    outcomes = List(
      outcome("won", "The calf is with its mother.")(Calf, "home"),
      outcome("lost", "The calf is gone.")(Calf, "stung", "drowned")
    ),
    // Air in seconds, of which there are twenty ticks each.
    status = Status(Calf.name, List(Gauge("air", the(Breath) - (now - my("air")), 20), Gauge("krill", my("eaten")))),
    // The crab is in the way: the first krill is in a notch in the rock behind it, and a calf has to eat them all. It
    // begins by snapping, so whoever goes straight there waits beside it until it rests, or is nipped.
    level = Level(
      List(
        "#~~~~~~~~~~~~~~~~~~~~~~#",
        "#  c               #####",
        "#       ####      Y*####",
        "####       #   #########",
        "#  *       #           #",
        "#      j   #    j      #",
        "#    #######           #",
        "#                 #    #",
        "#  *         J    # *  #",
        "#      ####       #    #",
        "#  M      #   *        #",
        "########################"
      ),
      Map(
        '#' -> List(place(Wall)),
        '~' -> List(place(Air)),
        '*' -> List(place(Krill)),
        'M' -> List(place(Mother)),
        'j' -> List(place(Jelly, "rising")),
        'J' -> List(place(Jelly, "sinking")),
        'Y' -> List(place(Crab, "snapping")),
        'c' -> List(place(Calf))
      )
    ),
    counts = counts,
    difficulty = difficulty,
    // Once a second.
    looksEvery = 20
  )
