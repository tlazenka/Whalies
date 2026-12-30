package slop.tests

import slop.*
import games.lagoon.Lagoon

/** Mistakes in a design that the check has to find, each of them made in a copy of Lagoon: "make test-schema".
  *
  * The mistakes about boxes are refused in two other places as well. What the file of a game refuses is in tests/, and
  * what Idris refuses is in idris/Slop/Unfair.idr. Those about what a game counts of its log, and what it adds to what
  * is tuned because of that, are refused here: what is written from a design that has none of them is held to its
  * least and its most by the game itself.
  */
object Mistakes:

  private val lagoon: World = Lagoon.world

  /** Lagoon with one of its components changed. */
  private def having(name: String)(change: Component => Component): World =
    lagoon.copy(components = lagoon.components.map(c => if c.name == name then change(c) else c))

  private val calfHitsJelly: Rule =
    hits("bump", "A calf gets to a jellyfish.")(Lagoon.Calf, Lagoon.Jelly)(iAm("swimming"))(Lagoon.Sting.toMine)

  private val crabNipsJelly: Rule =
    hits("pinch", "A crab gets to a jellyfish.")(Lagoon.Crab, Lagoon.Jelly)(iAm("snapping"))(Lagoon.Nipped.toMine)

  private val neverStung: Never =
    never("calf_in_jelly", "A calf is never where a jellyfish stings.")(Lagoon.Calf, Lagoon.Jelly)(itHitsMe)

  /** Lagoon as it was before boxes had to be small, in a game that asks for no more than that they keep away from the
    * edges of what is seen: one part in 1 is all of it. The check has nothing to say against that.
    */
  private val anySize: World =
    lagoon.copy(
      hurtIn = 1,
      hitIn = 1,
      components = lagoon.components.map(c =>
        if c.name == "jelly" then c.hazard(hit = List(inside(3)))
        else if c.name == "calf" then c.player(hurt = List(inside(2).in("swimming")), hit = List(around(0).in("swimming")))
        else c
      )
    )

  /** What is wrong, the world that has it, and some of the words that the check has to say about it. */
  private val mistakes: List[(String, World, String)] = List(
    ("a jellyfish that stings too near the edge of what is seen of it",
      having("jelly")(c => c.hazard(hit = List(inside(1, 4, 7, 4)))),
      "has to keep 2 away from every edge"),
    ("a jellyfish that stings in more than half of what is seen of it, as it did before boxes had to be small",
      having("jelly")(c => c.hazard(hit = List(inside(3)))),
      "where jelly hits has to be no more than one part in 2 of what is seen of it"),
    ("a jellyfish that stings in more than half of what is seen of it, down and not across",
      having("jelly")(c => c.hazard(hit = List(inside(4, 3, 4, 4)))),
      "has to be no more than one part in 2"),
    ("a jellyfish that stings beyond what is seen of it",
      having("jelly")(c => c.copy(hits = List(Fitted(true, 1, 1, 1, 1, Nil)))),
      "has to lie inside what is seen of it"),
    ("a calf that can be hurt wherever it is seen",
      having("calf")(c => c.copy(hurts = List(Fitted(true, 0, 0, 0, 0, Nil)))),
      "has to lie inside what is seen of it"),
    ("a calf that can be hurt in three quarters of what is seen of it, as it could before boxes had to be small",
      having("calf")(c => c.player(hurt = List(inside(2).in("swimming")), hit = List(around(0).in("swimming")))),
      "where calf can be hurt has to be no more than one part in 4 of what is seen of it"),
    ("a calf that can be hurt in a part more than a quarter of what is seen of it",
      having("calf")(c => c.player(hurt = List(inside(5, 6, 6, 6).in("swimming")), hit = List(around(0).in("swimming")))),
      "has to be no more than one part in 4"),
    ("a calf of which less is seen than its box is a quarter of",
      having("calf")(c => c.seenAs(1, 1, 14, 14).player(hurt = List(inside(5).in("swimming")), hit = List(around(1).in("swimming")))),
      "has to be no more than one part in 4"),
    ("a calf that bites less far than it is seen to reach",
      having("calf")(c => c.copy(hits = List(Fitted(false, 2, 2, 2, 2, Nil)))),
      "has to lie around what is seen of it"),
    ("a crab that nips too near the edge of what is seen of it",
      having("crab")(c => c.enemy(hit = List(inside(4, 1, 4, 7).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))),
      "has to keep 2 away from every edge"),
    ("a crab that nips in more than half of what is seen of it",
      having("crab")(c => c.enemy(hit = List(inside(3).in("snapping")), hurt = List(around(4, 0, 4, 0).in("resting")))),
      "where crab hits has to be no more than one part in 2 of what is seen of it"),
    ("a crab that nips beyond what is seen of it",
      having("crab")(c => c.copy(hits = List(Fitted(true, 1, 1, 1, 1, List("snapping"))))),
      "has to lie inside what is seen of it, for it is an enemy"),
    ("a crab that is harder to get than it looks",
      having("crab")(c => c.copy(hurts = List(Fitted(false, 2, 2, 2, 2, List("resting"))))),
      "has to lie around what is seen of it, for it is an enemy"),
    ("a jellyfish that can be hurt",
      having("jelly")(c => c.copy(hurts = List(Fitted(true, 0, 0, 0, 0, Nil)))),
      "a hazard cannot be hurt"),
    ("krill that hits",
      having("krill")(c => c.copy(hits = List(Fitted(false, 2, 2, 2, 2, Nil)))),
      "a target does not hit"),
    ("a box in a state that there is not",
      having("jelly")(c => c.hazard(hit = List(inside(4).in("flying")))),
      "has no state \"flying\""),
    ("a box that leaves nothing of what is seen",
      having("jelly")(c => c.hazard(hit = List(inside(8)))),
      "leaves nothing of what is seen"),
    ("two boxes for one state",
      having("jelly")(c => c.hazard(hit = List(inside(4), inside(5).in("rising")))),
      "is said more than once"),
    ("rock with a box, and on no side",
      having("wall")(c => c.copy(seen = Some(Box(0, 0, 16, 16)))),
      "is on no side"),
    ("boxes inside what is seen that may reach its edges",
      lagoon.copy(grace = 0),
      "at least one part away"),
    ("a calf that can be hurt in no more than one part in none of what is seen of it",
      lagoon.copy(hurtIn = 0),
      "that is 1 or more"),
    ("a game that asks for boxes smaller than Lagoon has them",
      lagoon.copy(hitIn = 3),
      "has to be no more than one part in 3"),
    ("a calf that hits a jellyfish",
      lagoon.copy(rules = lagoon.rules :+ calfHitsJelly),
      "the one does not hit the other"),
    ("a crab that nips a jellyfish",
      lagoon.copy(rules = lagoon.rules :+ crabNipsJelly),
      "crab is an enemy and jelly a hazard, and the one does not hit the other"),
    ("something that must never be so, and asks about a hit",
      lagoon.copy(never = lagoon.never :+ neverStung),
      "asks whether boxes touch"),
    ("something that is called what every file calls a table of its own",
      lagoon.copy(components = lagoon.components :+ Component("retry", "Something that is tried again").at.shown('r')),
      "the name of the component \"retry\" is taken"),
    ("something that is called what every file calls what its log comes to",
      lagoon.copy(components = lagoon.components :+ Component("tally", "Something that is counted on").at.shown('t')),
      "the name of the component \"tally\" is taken"),
    ("a count of something that the log has no line for",
      lagoon.copy(counts = lagoon.counts :+ Count("bubbles", "Bubbles that the calf has blown", reached(Lagoon.Calf, "bubbling"))),
      "counts \"calf.bubbling\", and the log has no such line"),
    ("a count of the last ticks, of fewer than none",
      lagoon.copy(counts = lagoon.counts :+ Count("lately", "Nips of late", lately(-5)(often(Lagoon.Nip)))),
      "fewer ticks than none"),
    ("a count of how often the game was gone back to of late, which is no count of lines",
      lagoon.copy(counts = lagoon.counts :+ Count("again", "Times that the game was gone back to of late", lately(1200)(goneBack))),
      "lately takes what one of those two gives"),
    ("a count that asks about a row, and not about the log",
      lagoon.copy(counts = lagoon.counts :+ Count("deep", "How deep the calf is", my("y"))),
      "asks the log for something that is not made of numbers"),
    ("a count of what is tuned, and not of the log alone",
      lagoon.copy(counts = lagoon.counts :+
        Count("wanted", "Krill that the calf has yet to eat", the(Lagoon.Hunger) - reached(Lagoon.Krill, "eaten"))),
      "asks what hunger is tuned to, and what is counted follows from the log alone"),
    ("two counts that are called the same",
      lagoon.copy(counts = lagoon.counts :+ Count("nips", "Nips, once more", often(Lagoon.Nip))),
      "there is more than one count \"nips\""),
    ("a machine that asks the log",
      lagoon.copy(machines = lagoon.machines :+ Lagoon.Calf.on(Tick).from("swimming").when(often(Lagoon.Nip) > 3).to("stung")),
      "asks the log, and only what a game counts and what follows from that does"),
    ("the game adding to something that cannot be tuned",
      lagoon.copy(difficulty = lagoon.difficulty :+ Follows("luck", "A calf has more luck each time.", goneBack, 0, 5)),
      "what the game adds to luck: there is no tunable \"luck\""),
    ("the game adding something before anything has happened",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Hunger.follows("A calf has to eat more for each time that the game was gone back to.")(num(1) + goneBack).between(0, 3)),
      "is 1 as long as nothing has happened, and has to be nothing then"),
    ("the game adding without a least and a most",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Hunger.follows("A calf has to eat more for each time that the game was gone back to.")(goneBack)),
      "which are not the same"),
    ("the game adding no less than something",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Hunger.follows("A calf has to eat more for each time that the game was gone back to.")(goneBack).between(1, 3)),
      "a least that is not more than nothing"),
    ("the game adding to one thing by two rules",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Breath.follows("A calf has more air for each krill that it has eaten.")(reached(Lagoon.Krill, "eaten")).between(0, 5)),
      "there is more than one rule for what the game adds to \"breath\""),
    ("what follows from the log following from something else that does",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Hunger.follows("A calf has to eat more for each time that the game was gone back to.")(
          (the(Lagoon.Breath) - 600) * goneBack).between(0, 3)),
      "does not follow from something else that does"),
    ("a rule for what the game adds that is no sentence",
      lagoon.copy(difficulty = lagoon.difficulty :+ Lagoon.Hunger.follows("more to eat after going back")(goneBack).between(0, 3)),
      "with a full stop at the end"),
    ("a rule for what the game adds that makes a sentence too long for the story",
      lagoon.copy(difficulty = lagoon.difficulty :+
        Lagoon.Hunger.follows("A calf has to eat more krill before its mother takes it along for each time that the game was gone back to.")(
          goneBack).between(0, 3)),
      "and the longest that is shown whole has 127"),
    ("a game that adds something because of its log, and never looks at it",
      lagoon.copy(looksEvery = 0),
      "it has to look at its log once in so many ticks")
  )

  def main(args: Array[String]): Unit =
    var missed = 0
    val unprovoked = Check.of(lagoon)
    if unprovoked.nonEmpty then
      missed += 1
      unprovoked.foreach(line => System.err.println("Lagoon as it is: " + line))
    val roomy = Check.of(anySize)
    if roomy.nonEmpty then
      missed += 1
      roomy.foreach(line => System.err.println("Lagoon with larger boxes, where boxes can be any size: " + line))
    for (what, world, words) <- mistakes do
      val said = Check.of(world)
      if said.exists(line => line.contains(words)) then println("refused: " + what)
      else
        missed += 1
        System.err.println("not refused: " + what + ". The check was to say \"" + words + "\", and said: " +
          (if said.isEmpty then "nothing" else said.mkString("; ")))
    if missed > 0 then sys.exit(1)
    println("The check refuses all " + mistakes.length.toString + " mistakes, and says nothing against Lagoon, nor against its larger boxes where they can be any size.")
