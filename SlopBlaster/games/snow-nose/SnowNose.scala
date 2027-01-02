package games.snownose

import slop.*

/** Snow Nose, told: somebody types what Whaley is to do, and reads what comes of it. A tick of this world is a turn.
  *
  * Here is what its file and its log have: who and what is in the room, the commands, what has been told, and what is
  * counted. What a command does is in C and in Demandada. games/snow-nose/rules has the rules of the kit snow-nose of
  * llm-specs, held to its recordings, and games/snow-nose/story the story, which gives orders by them.
  *
  * All of it is between two turns here: whoever stands still somewhere goes on from there. A cell has 16 parts.
  */
object SnowNose:

  /** From a number up to the one before another */
  private def from(column: String, least: Long, end: Long): Option[Expr] = Some(my(column) >= least && my(column) < end)

  private val across = ("across", "and so many parts further to the right, from the left edge of that cell")
  private val down = ("down", "and so many parts further down, from its top edge")

  // ---- who and what is there. In a picture in letters the later ones are drawn over the earlier ones.

  val Plant: Component = Component("plant", "A plant. 1 is beside the door, to its west, 2 to its east, and 3 is on the island").at
    .state("plain", 'p')
    .state("marked", 'P', "Plant # is marked.")
  val Door: Component = Component("door", "The door of the house, in the wall to the north").at
    .state("shut", 'D')
    .state("open", 'd', "The door is open.")
  val Toy: Component = Component("toy", "Whaley's toy. It floats, and where it lies in the water it can be stood on").at
    .int(across._1, across._2, 8, from("across", 0, 16))
    .int(down._1, down._2, 8, from("down", 0, 16))
    .state("aboard", ' ', "The toy is on Whaley's back.")
    .state("afloat", 'o', "The toy is in the water.")
  val Visitor: Component = Component("visitor", "Who comes after Whaley, unless both plants beside the door are marked").at
    .state("away", ' ')
    .state("there", 'V', "A visitor is at the door.")
  val Player: Component = Component("player", "Whaley, whom somebody plays").at
    .int(across._1, across._2, 8, from("across", 0, 16))
    .int(down._1, down._2, 8, from("down", 0, 16))
    .int("height", "how high he stands, in parts: 0 in the water, 16 on the island or on the toy, 32 on a bank", 16, from("height", 0, 64))
    .int("face", "which way he looks: 0 north, 1 east, 2 south, 3 west", 0, from("face", 0, 4))
    .int("wet", "1 if he has been in the water with the toy on his back, and shakes himself when he is out of it", 0, from("wet", 0, 2))
    .state("island", '@', "Whaley is on the island.")
    .state("north_of_island", '@', "Whaley is in the water north of the island.")
    .state("west_of_island", '@', "Whaley is in the water west of the island.")
    .state("east_of_island", '@', "Whaley is in the water east of the island.")
    .state("west_bank", '@', "Whaley is on the west bank.")
    .state("north_bank", '@', "Whaley is on the north bank.")
    .state("east_bank", '@', "Whaley is on the east bank.")
    .state("inside", ' ', "Whaley is in the house.")

  // ---- the commands, each of which is a turn

  val Start: Event = input("start", "The game begins.")
  val Look: Event = input("look", "Whaley looks around.")
  val Inventory: Event = input("inventory", "What does Whaley carry?")
  val North: Event = input("north", "Whaley goes north.")
  val East: Event = input("east", "Whaley goes east.")
  val South: Event = input("south", "Whaley goes south.")
  val West: Event = input("west", "Whaley goes west.")
  val Take: Event = input("take", "Whaley takes the toy.")
  val Stand: Event = input("stand", "Whaley stands on the toy.")
  val Mark: Event = input("mark", "Whaley marks this plant, or the one that is there if none is named.")
  val Call: Event = input("call", "Whaley calls.")
  val Wait: Event = input("wait", "Time passes.")

  // ---- what comes of them, besides the states above

  val Tells: Event = told("tells", "The story tells the text with this number.")
  val Stops: Event = told("stops", "The story stops in the middle of a turn: which exception that is, and in which line of it.")

  /** The room, from above, with north at its top: this is content/island.json of the kit, with a blank where nothing but
    * ground and water is. The island is from the 8th to the 12th column, and the banks are along the other sides.
    */
  val level: Level = Level(
    List(
      "                        ",
      "        p D  p          ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "                        ",
      "         @              ",
      "                        ",
      "            p           ",
      "                        ",
      "           V            ",
      "                        "
    ),
    Map(
      'p' -> List(place(Plant)),
      'D' -> List(place(Door)),
      '@' -> List(place(Toy), place(Player)),
      'V' -> List(place(Visitor))
    )
  )

  // ---- what the game counts of its log. The file of a game says it: SELECT name, value, says FROM tally.

  val counts: List[Count] = List(
    Count("turns", "Turns that have been played", now),
    Count("shakes", "Times that the toy has come off Whaley's back", reached(Toy, "afloat")),
    Count("marks", "Plants that are marked", reached(Plant, "marked")),
    Count("calls", "Times that Whaley has called", often(Call)),
    Count("visits", "Times that a visitor has come", reached(Visitor, "there")),
    Count("back", "Times that the game was gone back to, and played on from there", goneBack)
  )

  val world: World = World(
    id = "snow_nose",
    title = "Snow Nose",
    says = "Whaley is on an island in a pond, with a toy on his back. Across the water is a door.",
    source = "games/snow-nose/SnowNose.scala",
    ticksPerSecond = 1,
    cell = 16,
    grace = 1,
    hurtIn = 1,
    hitIn = 1,
    tunables = Nil,
    components = List(Plant, Door, Toy, Visitor, Player),
    events = List(Start, Look, Inventory, North, East, South, West, Take, Stand, Mark, Call, Wait, Tells, Stops),
    machines = Nil,
    rules = Nil,
    never = Nil,
    outcomes = List(outcome("home", "Whaley is in the house.")(Player, "inside")),
    status = Status(Player.name, List(Gauge("x", my("x")), Gauge("y", my("y")), Gauge("height", my("height")))),
    level = level,
    counts = counts,
    playedBy = "snow_nose_turn"
  )
