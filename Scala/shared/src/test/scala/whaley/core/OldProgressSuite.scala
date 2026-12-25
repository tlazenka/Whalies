package whaley.core

/** The records this port wrote before it had the original's saved game. */
class OldProgressSuite extends munit.FunSuite:
  private def stateOf(old: OldProgress): GameState = SavedGame.read(old.savedGame).get

  test("settings and checkpoints become a saved game"):
    val old = OldProgress.read("whaley-progress|1\n2|false|true\nwhaley-checkpoint|1|4|ExtraBounce|28|480|9|0,1,28").get
    assert(old.isInvincible)
    val state = stateOf(old)
    assertEquals(state.levelsAchieved, 4, "a level that was begun is open")
    assert(!state.hasExtraBounce)
    val level = state.levels(3)
    assertEquals(level.checkpoint, Some(28))
    assertEquals(level.captured.toVector, Vector(0, 1, 28))
    assertEquals(level.gameMode, GameMode.ExtraBounce)
    assertEquals(level.totalTime, 8.0)
    assertEquals(level.bubblesUsed, 9)
    assertEquals(state.levels(0).checkpoint, None)

  test("a finished game stays finished"):
    val old = OldProgress.read("whaley-progress|1\n7|true|false").get
    assert(!old.isInvincible)
    assert(stateOf(old).isFinished)
    assert(stateOf(old).hasExtraBounce)

  test("anything else is nothing"):
    val settings = Vector("", "whaley-progress|2\n1|true|false", "whaley-progress|1", "whaley-progress|1\n0|true|false",
      "whaley-progress|1\n8|true|false", "whaley-progress|1\n1|TRUE|false", "whaley-progress|1\n1|true|maybe",
      "whaley-progress|1\n1|true|false|extra", "whaley-progress|1\n1|true|false\n")
    val checkpoints = Vector("broken-checkpoint", "whaley-checkpoint|2|4|Normal|1|300|5|0,1", "whaley-checkpoint|1|9|Normal|1|300|5|0,1",
      "whaley-checkpoint|1|4|Odd|1|300|5|0,1", "whaley-checkpoint|1|4|Normal|1|-3|5|0,1", "whaley-checkpoint|1|4|Normal|2|300|5|0,1",
      "whaley-checkpoint|1|4|Normal|1|300|5|")
    for text <- settings ++ checkpoints.map(line => s"whaley-progress|1\n1|true|false\n$line") do assert(OldProgress.read(text).isEmpty, text)
