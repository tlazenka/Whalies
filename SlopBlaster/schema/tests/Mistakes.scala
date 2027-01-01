package slop.tests

import slop.*
import trial.Trial

/** Mistakes in a design that the check has to find, each of them made in a copy of the world of the tests: "make test-schema".
  *
  * The mistakes about boxes are refused in two other places as well. What the file of a game refuses is in tests/, and
  * what Idris refuses is in idris/Slop/Unfair.idr. Those about what a game counts of its log, and what it adds to what
  * is tuned because of that, are refused here: what is written from a design that has none of them is held to its
  * least and its most by the game itself.
  */
object Mistakes:

  private val trial: World = Trial.world

  /** That world with one of its components changed. */
  private def having(name: String)(change: Component => Component): World =
    trial.copy(components = trial.components.map(c => if c.name == name then change(c) else c))

  private val swimmerHitsThorn: Rule =
    hits("bump", "A swimmer gets to a thorn.")(Trial.Swimmer, Trial.Thorn)(iAm("swimming"))(Trial.Sting.toMine)

  private val trapNipsThorn: Rule =
    hits("pinch", "A trap gets to a thorn.")(Trial.Trap, Trial.Thorn)(iAm("snapping"))(Trial.Nipped.toMine)

  private val neverStung: Never =
    never("swimmer_in_thorn", "A swimmer is never where a thorn stings.")(Trial.Swimmer, Trial.Thorn)(itHitsMe)

  /** The same world as it was before boxes had to be small, in a game that asks for no more than that they keep away from the
    * edges of what is seen: one part in 1 is all of it. The check has nothing to say against that.
    */
  private val anySize: World =
    trial.copy(
      hurtIn = 1,
      hitIn = 1,
      components = trial.components.map(c =>
        if c.name == "thorn" then c.hazard(hit = List(inside(3)))
        else if c.name == "swimmer" then c.player(hurt = List(inside(2).in("swimming")), hit = List(around(0).in("swimming")))
        else c
      )
    )

  /** What is wrong, the world that has it, and some of the words that the check has to say about it. */
  private val mistakes: List[(String, World, String)] = List(
    ("a thorn that stings too near the edge of what is seen of it",
      having("thorn")(c => c.hazard(hit = List(inside(1, 4, 7, 4)))),
      "has to keep 2 away from every edge"),
    ("a thorn that stings in more than half of what is seen of it, as it did before boxes had to be small",
      having("thorn")(c => c.hazard(hit = List(inside(3)))),
      "where thorn hits has to be no more than one part in 2 of what is seen of it"),
    ("a thorn that stings in more than half of what is seen of it, down and not across",
      having("thorn")(c => c.hazard(hit = List(inside(4, 3, 4, 4)))),
      "has to be no more than one part in 2"),
    ("a thorn that stings beyond what is seen of it",
      having("thorn")(c => c.copy(hits = List(Fitted(true, 1, 1, 1, 1, Nil)))),
      "has to lie inside what is seen of it"),
    ("a swimmer that can be hurt wherever it is seen",
      having("swimmer")(c => c.copy(hurts = List(Fitted(true, 0, 0, 0, 0, Nil)))),
      "has to lie inside what is seen of it"),
    ("a swimmer that can be hurt in three quarters of what is seen of it, as it could before boxes had to be small",
      having("swimmer")(c => c.player(hurt = List(inside(2).in("swimming")), hit = List(around(0).in("swimming")))),
      "where swimmer can be hurt has to be no more than one part in 4 of what is seen of it"),
    ("a swimmer that can be hurt in a part more than a quarter of what is seen of it",
      having("swimmer")(c => c.player(hurt = List(inside(5, 6, 6, 6).in("swimming")), hit = List(around(0).in("swimming")))),
      "has to be no more than one part in 4"),
    ("a swimmer of which less is seen than its box is a quarter of",
      having("swimmer")(c => c.seenAs(1, 1, 14, 14).player(hurt = List(inside(5).in("swimming")), hit = List(around(1).in("swimming")))),
      "has to be no more than one part in 4"),
    ("a swimmer that bites less far than it is seen to reach",
      having("swimmer")(c => c.copy(hits = List(Fitted(false, 2, 2, 2, 2, Nil)))),
      "has to lie around what is seen of it"),
    ("a trap that nips too near the edge of what is seen of it",
      having("trap")(c => c.enemy(hit = List(inside(4, 1, 4, 7).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))),
      "has to keep 2 away from every edge"),
    ("a trap that nips in more than half of what is seen of it",
      having("trap")(c => c.enemy(hit = List(inside(3).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))),
      "where trap hits has to be no more than one part in 2 of what is seen of it"),
    ("a trap that nips beyond what is seen of it",
      having("trap")(c => c.copy(hits = List(Fitted(true, 1, 1, 1, 1, List("snapping"))))),
      "has to lie inside what is seen of it, for it is an enemy"),
    ("a trap that is harder to get than it looks",
      having("trap")(c => c.copy(hurts = List(Fitted(false, 2, 2, 2, 2, List("resting"))))),
      "has to lie around what is seen of it, for it is an enemy"),
    ("a thorn that can be hurt",
      having("thorn")(c => c.copy(hurts = List(Fitted(true, 0, 0, 0, 0, Nil)))),
      "a hazard cannot be hurt"),
    ("food that hits",
      having("food")(c => c.copy(hits = List(Fitted(false, 2, 2, 2, 2, Nil)))),
      "a target does not hit"),
    ("a box in a state that there is not",
      having("thorn")(c => c.hazard(hit = List(inside(4).in("flying")))),
      "has no state \"flying\""),
    ("a box that leaves nothing of what is seen",
      having("thorn")(c => c.hazard(hit = List(inside(8)))),
      "leaves nothing of what is seen"),
    ("two boxes for one state",
      having("thorn")(c => c.hazard(hit = List(inside(4), inside(5).in("rising")))),
      "is said more than once"),
    ("rock with a box, and on no side",
      having("wall")(c => c.copy(seen = Some(Box(0, 0, 16, 16)))),
      "is on no side"),
    ("boxes inside what is seen that may reach its edges",
      trial.copy(grace = 0),
      "at least one part away"),
    ("a swimmer that can be hurt in no more than one part in none of what is seen of it",
      trial.copy(hurtIn = 0),
      "that is 1 or more"),
    ("a game that asks for boxes smaller than Trial has them",
      trial.copy(hitIn = 3),
      "has to be no more than one part in 3"),
    ("a swimmer that hits a thorn",
      trial.copy(rules = trial.rules :+ swimmerHitsThorn),
      "the one does not hit the other"),
    ("a trap that nips a thorn",
      trial.copy(rules = trial.rules :+ trapNipsThorn),
      "trap is an enemy and thorn a hazard, and the one does not hit the other"),
    ("something that must never be so, and asks about a hit",
      trial.copy(never = trial.never :+ neverStung),
      "asks whether boxes touch"),
    ("something that is called what every file calls a table of its own",
      trial.copy(components = trial.components :+ Component("retry", "Something that is tried again").at.shown('r')),
      "the name of the component \"retry\" is taken"),
    ("something that is called what every file calls what its log comes to",
      trial.copy(components = trial.components :+ Component("tally", "Something that is counted on").at.shown('t')),
      "the name of the component \"tally\" is taken"),
    ("a count of something that the log has no line for",
      trial.copy(counts = trial.counts :+ Count("bubbles", "Bubbles that the swimmer has blown", reached(Trial.Swimmer, "bubbling"))),
      "counts \"swimmer.bubbling\", and the log has no such line"),
    ("a count of the last ticks, of fewer than none",
      trial.copy(counts = trial.counts :+ Count("lately", "Nips of late", lately(-5)(often(Trial.Nip)))),
      "fewer ticks than none"),
    ("a count of how often the game was gone back to of late, which is no count of lines",
      trial.copy(counts = trial.counts :+ Count("again", "Times that the game was gone back to of late", lately(1200)(goneBack))),
      "lately takes what one of those two gives"),
    ("a count that asks about a row, and not about the log",
      trial.copy(counts = trial.counts :+ Count("deep", "How deep the swimmer is", my("y"))),
      "asks the log for something that is not made of numbers"),
    ("a count of what is tuned, and not of the log alone",
      trial.copy(counts = trial.counts :+
        Count("wanted", "Food that the swimmer has yet to eat", the(Trial.Hunger) - reached(Trial.Food, "eaten"))),
      "asks what hunger is tuned to, and what is counted follows from the log alone"),
    ("two counts that are called the same",
      trial.copy(counts = trial.counts :+ Count("nips", "Nips, once more", often(Trial.Nip))),
      "there is more than one count \"nips\""),
    ("a machine that asks the log",
      trial.copy(machines = trial.machines :+ Trial.Swimmer.on(Tick).from("swimming").when(often(Trial.Nip) > 3).to("stung")),
      "asks the log, and only what a game counts and what follows from that does"),
    ("the game adding to something that cannot be tuned",
      trial.copy(difficulty = trial.difficulty :+ Follows("luck", "A swimmer has more luck each time.", goneBack, 0, 5)),
      "what the game adds to luck: there is no tunable \"luck\""),
    ("the game adding something before anything has happened",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Hunger.follows("A swimmer has to eat more for each time that the game was gone back to.")(num(1) + goneBack).between(0, 3)),
      "is 1 as long as nothing has happened, and has to be nothing then"),
    ("the game adding without a least and a most",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Hunger.follows("A swimmer has to eat more for each time that the game was gone back to.")(goneBack)),
      "which are not the same"),
    ("the game adding no less than something",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Hunger.follows("A swimmer has to eat more for each time that the game was gone back to.")(goneBack).between(1, 3)),
      "a least that is not more than nothing"),
    ("the game adding to one thing by two rules",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Breath.follows("A swimmer has more air for each food that it has eaten.")(reached(Trial.Food, "eaten")).between(0, 5)),
      "there is more than one rule for what the game adds to \"breath\""),
    ("what follows from the log following from something else that does",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Hunger.follows("A swimmer has to eat more for each time that the game was gone back to.")(
          (the(Trial.Breath) - 600) * goneBack).between(0, 3)),
      "does not follow from something else that does"),
    ("a rule for what the game adds that is no sentence",
      trial.copy(difficulty = trial.difficulty :+ Trial.Hunger.follows("more to eat after going back")(goneBack).between(0, 3)),
      "with a full stop at the end"),
    ("a rule for what the game adds that makes a sentence too long for the story",
      trial.copy(difficulty = trial.difficulty :+
        Trial.Hunger.follows("A swimmer has to eat more food before the goal takes it along for each time that the game was gone back to.")(
          goneBack).between(0, 3)),
      "and the longest that is shown whole has 127"),
    ("a game that adds something because of its log, and never looks at it",
      trial.copy(looksEvery = 0),
      "it has to look at its log once in so many ticks")
  )

  def main(args: Array[String]): Unit =
    var missed = 0
    val unprovoked = Check.of(trial)
    if unprovoked.nonEmpty then
      missed += 1
      unprovoked.foreach(line => System.err.println("Trial as it is: " + line))
    val roomy = Check.of(anySize)
    if roomy.nonEmpty then
      missed += 1
      roomy.foreach(line => System.err.println("Trial with larger boxes, where boxes can be any size: " + line))
    for (what, world, words) <- mistakes do
      val said = Check.of(world)
      if said.exists(line => line.contains(words)) then println("refused: " + what)
      else
        missed += 1
        System.err.println("not refused: " + what + ". The check was to say \"" + words + "\", and said: " +
          (if said.isEmpty then "nothing" else said.mkString("; ")))
    if missed > 0 then sys.exit(1)
    println("The check refuses all " + mistakes.length.toString + " mistakes, and says nothing against Trial, nor against its larger boxes where they can be any size.")
