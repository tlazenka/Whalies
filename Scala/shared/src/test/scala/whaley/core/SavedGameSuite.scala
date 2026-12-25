package whaley.core

import whaley.cocos.*

class SavedGameSuite extends munit.FunSuite:
  private def fresh: GameState = GameState.fresh(Random())

  test("a saved game is read back as it was written"):
    val state = fresh
    state.levelsAchieved = 4
    state.hasExtraBounce = false
    state.poppedLetters(3) = true
    state.transparentCredits = true
    val level = state.levels(1)
    level.captured += 7
    level.captured += 0
    level.checkpoint = Some(0)
    level.totalTime = 12.25
    level.gameMode = GameMode.ExtraBounce
    level.scores(1).highScore = 1234
    level.scores(1).bestTime = 33.5
    val text = SavedGame.write(state)
    val read = SavedGame.read(text).get
    assertEquals(SavedGame.write(read), text)
    assertEquals(read.levelsAchieved, 4)
    assert(read.poppedLetters(3) && !read.poppedLetters(2))
    assertEquals(read.levels(1).captured.toVector, Vector(7, 0))
    assertEquals(read.levels(1).checkpoint, Some(0))
    assertEquals(read.levels(1).totalTime, 12.25)
    assertEquals(read.levels(1).scores(1).bestTime, 33.5)
    assert(read.levels(0).scores(0).bestTime > 1e300, "a time that was never set is no time")

  test("games the original saved are read and written as they are"):
    for name <- Vector("saved-game-menu", "saved-game-odd", "finished-game-menu", "level1-last-coin") do
      val text = Recordings.named(name).savedGame
      assertEquals(SavedGame.read(text).map(state => SavedGame.write(state)), Some(text), name)

  test("a mode that the game does not have is kept"):
    val state = fresh
    state.levels(0).gameMode = GameMode.of(-1)
    val read = SavedGame.read(SavedGame.write(state)).get
    assertEquals(read.levels(0).gameMode, GameMode.Unknown(-1))
    assertEquals(read.levels(0).gameMode.number, -1)

  test("anything else is no saved game"):
    val text = SavedGame.write(fresh)
    assert(SavedGame.read(text).nonEmpty)
    val broken = Vector(
      "" -> "nothing",
      "whaley" -> "something else",
      text.dropRight(1) -> "cut off",
      text.take(text.length / 2) -> "cut in half",
      s"$text\n" -> "with something after it",
      changed(text, "int 1\n", "int 01\n") -> "a number written otherwise",
      changed(text, "int 1\n", "int 99999999999\n") -> "a number too large",
      changed(text, "bool 1\n", "bool 2\n") -> "neither yes nor no",
      changed(text, "key levels\n", "key level\n") -> "another key")
    for (text, what) <- broken do assert(SavedGame.read(text).isEmpty, what)

  private def changed(text: String, old: String, other: String): String =
    val at = text.indexOf(old)
    assert(at >= 0, old)
    text.take(at) + other + text.drop(at + old.length)

  test("a level is taken up at its last coin"):
    val state = fresh
    state.levels(0).captured += 28
    state.levels(0).checkpoint = Some(28)
    val app = WhaleyApp(WhaleyConfig(entry = Entry.InLevel(1, GameMode.Normal), savedGame = SavedGame.write(state)))
    val game = app.levelsOnScreen(0)
    val coin = game.map.things.collectFirst { case LevelThing.OfCoin(at, 28) => at }
    assertEquals(Some(game.whale.at), coin)
    assert(game.coinsLeft.nonEmpty)
    assert(!game.coinsLeft.exists(coin => coin.number == 28), "the coin is gone")
