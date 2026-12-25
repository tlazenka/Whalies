package whaley.core

/** The recordings of the original game, which its C port is held to as well. Every frame has the same state, every sound and saved
  * game is asked for at the same time, and everything drawn is the same, in the original look and in today's.
  */
class TraceSuite extends munit.FunSuite:
  /** On the JVM all of them are played. The others play a few, unless WHALEY_ALL_TRACES is set for the build. */
  private val few = Vector("app-life-level", "finishing-the-game", "level1-last-coin", "level3-death-restart", "level4-last-coin",
    "level4-stalls", "menu-knock", "menu-lost-fingers", "menu-zoom", "modes", "saved-game-odd", "small-screen-menu")
  private val chosen = Recordings.all.filter(recording => TestSettings.playsAll || few.contains(recording.name))
  private val tally = Tally()
  private var played = 0

  for recording <- chosen do
    test(s"as recorded: ${recording.name}"):
      val replay = TraceReplay(recording.name, recording.trace, withLook = true, tally)
      assert(replay.run(), replay.problems)
      assertEquals(replay.frames, recording.frames)
      assertEquals(replay.pictures.hex, recording.pictures, "what the original look draws")
      assertEquals(replay.picturesOfLook.hex, recording.picturesOfLook, "what today's look draws")
      played += 1

  test("the original takes every way that the machines have, and no other"):
    assume(played == Recordings.all.length, "this takes all recordings")
    val ways = Machines.OfTheGame.flatMap(sampled => sampled.ways)
    assertEquals(ways.filter(way => tally.count(way) == 0), Vector(), "ways that it never takes")
    assertEquals(tally.ways.filter(way => !ways.contains(way)), Vector(), "ways that Machines has no sample of")

  test("a recording that differs is noticed"):
    assert(!playChanged("O snd.play ", "O snd.stop "), "another sound")
    assert(!playChanged(".rot=0\n", ".rot=1\n"), "another angle")
    assert(playChanged("\nM ", "\nM "))

  /** Whether a recording is still the same with something else in it, once. */
  private def playChanged(old: String, other: String): Boolean =
    val trace = Recordings.named("menu-knock").trace
    val at = trace.indexOf(old)
    assert(at >= 0, "nothing to change")
    val replay = TraceReplay("changed", trace.take(at) + other + trace.drop(at + old.length))
    val isSame = replay.run()
    assertEquals(isSame, replay.problems.isEmpty)
    isSame
