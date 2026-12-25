package whaley.core

/** The saved game. The original archives its GameState with NSKeyedArchiver, whose layout is Apple's; this has the same
  * fields, in the order and with the types the original's coders give them, as text. It is the C core's format
  * (C/core/wy_save.c), so the ports can read each other's games. What the coders lose is lost here too: times and angles
  * are single precision, and a best time that was never set comes back as infinity.
  *
  *   obj <class> <number of keys>      an object, then its keys
  *   key <name>                        each followed by its value:
  *   int <decimal>, bool <0|1>, float <the bits as 8 hex digits>, str <length> and the text on a line of its own, null
  */
object SavedGame:
  def write(state: GameState): String = SavedGameWriter().write(state)

  /** Nothing unless the text is exactly what `write` makes: the game only ever reads what it wrote. */
  def read(text: String): Option[GameState] =
    try Some(SavedGameReader(text).read())
    catch case _: NotASavedGame => None

/** Where the text and what `write` makes part. */
private final class NotASavedGame(line: String) extends RuntimeException(line)

private final class SavedGameWriter:
  private val out = new StringBuilder

  private def line(text: String): Unit = out.append(text).append("\n")
  private def int(key: String, value: Int): Unit =
    line(s"key $key")
    line(s"int $value")
  private def bool(key: String, value: Boolean): Unit =
    line(s"key $key")
    line(if value then "bool 1" else "bool 0")
  private def float(key: String, value: Double): Unit =
    val hex = Integer.toHexString(java.lang.Float.floatToIntBits(value.toFloat))
    line(s"key $key")
    line("float " + "0" * (8 - hex.length) + hex)
  private def obj(name: String, keys: Int): Unit = line(s"obj $name $keys")
  private def number(value: Int): Unit =
    obj("NSNumber", 1)
    int("v", value)

  /** An array, or what a dictionary has under its keys. */
  private def list[A](name: String, items: Vector[A], keys: Int)(write: (A, Int) => Unit): Unit =
    obj(name, keys)
    int("NS.count", items.length)
    for (item, i) <- items.zipWithIndex do write(item, i)

  private def array[A](items: Vector[A])(write: A => Unit): Unit =
    list("NSMutableArray", items, items.length + 1) { (item, i) =>
      line(s"key NS.object.$i")
      write(item)
    }

  def write(state: GameState): String =
    obj("GameState", 5)
    int("levelsAchieved", state.levelsAchieved)
    bool("hasExtraBounce", state.hasExtraBounce)
    line("key levels")
    array(state.levels)(level => write(level))
    line("key transparentGameTitleCharacters")
    array(state.poppedLetters.toVector)(isPopped => if isPopped then number(1) else line("null"))
    bool("transparentCredits", state.transparentCredits)
    out.toString

  private def write(level: Level): Unit =
    obj("Level", 9)
    int("num", level.number)
    line("key collectiblesCaptured")
    array(level.captured.toVector)(coin => number(coin))
    int("checkpointIndex", level.checkpoint.getOrElse(-1))
    int("bubblesUsed", level.bubblesUsed)
    float("totalTime", level.totalTime)
    float("levelImageRotation", level.pictureRotation)
    int("totalCollectibles", level.totalCollectibles)
    int("gameMode", level.gameMode.number)
    line("key scores")
    list("NSMutableDictionary", level.scores, 2 * level.scores.length + 1) { (score, mode) =>
      line(s"key NS.key.$mode")
      line("str 1")
      line(mode.toString)
      line(s"key NS.object.$mode")
      write(score)
    }

  private def write(score: Score): Unit =
    obj("Score", 4)
    int("bestCollectiblesCaptured", score.bestCollectiblesCaptured)
    int("bestBubblesUsed", score.bestBubblesUsed)
    int("highScore", score.highScore)
    float("bestTime", score.bestTime)

private final class SavedGameReader(text: String):
  private var place = 0

  private def line(): String =
    val end = text.indexOf("\n", place)
    if end < 0 then throw NotASavedGame("the end")
    val found = text.substring(place, end)
    place = end + 1
    found

  private def expect(wanted: String): Unit =
    val found = line()
    if found != wanted then throw NotASavedGame(found)

  /** What comes after `word` and a space. */
  private def after(word: String): String =
    val found = line()
    if found.startsWith(word + " ") then found.substring(word.length + 1) else throw NotASavedGame(found)

  /** A whole number that fits 32 bits, written the one way it is written. */
  private def number(word: String): Int =
    val digits = after(word)
    digits.toIntOption.filter(value => value.toString == digits).getOrElse(throw NotASavedGame(digits))

  private def int(key: String): Int =
    expect(s"key $key")
    number("int")
  private def bool(key: String): Boolean =
    expect(s"key $key")
    number("bool") match
      case 0 => false
      case 1 => true
      case other => throw NotASavedGame(other.toString)
  private def float(key: String): Double =
    expect(s"key $key")
    val hex = after("float")
    if hex.length != 8 || !hex.forall(digit => "0123456789abcdef".contains(digit)) then throw NotASavedGame(hex)
    java.lang.Float.intBitsToFloat(java.lang.Long.parseLong(hex, 16).toInt).toDouble
  private def boxed(): Int =
    expect("obj NSNumber 1")
    int("v")

  /** Reads an array's items, of which there are at most so many. */
  private def array[A](most: Int)(read: Int => A): Vector[A] =
    val count = number("obj NSMutableArray") - 1
    if count < 0 || count > most || int("NS.count") != count then throw NotASavedGame(count.toString)
    for i <- (0 until count).toVector yield
      expect(s"key NS.object.$i")
      read(i)

  def read(): GameState =
    val state = GameState()
    expect("obj GameState 5")
    state.levelsAchieved = int("levelsAchieved")
    state.hasExtraBounce = bool("hasExtraBounce")
    expect("key levels")
    val levels = array(GameState.MaxLevels)(i => read(state.levels(i)))
    expect("key transparentGameTitleCharacters")
    val letters = array(state.poppedLetters.length)(i => state.poppedLetters(i) = isPopped())
    if levels.length != GameState.MaxLevels || letters.length != state.poppedLetters.length then throw NotASavedGame("too short")
    state.transparentCredits = bool("transparentCredits")
    if place != text.length then throw NotASavedGame("more")
    state

  private def isPopped(): Boolean =
    val before = place
    if line() == "null" then false
    else
      place = before
      if boxed() != 1 then throw NotASavedGame("a letter")
      true

  private def read(level: Level): Unit =
    expect("obj Level 9")
    if int("num") != level.number then throw NotASavedGame("another level")
    expect("key collectiblesCaptured")
    array(512)(_ => boxed()).foreach(coin => level.captured += coin)
    val checkpoint = int("checkpointIndex")
    level.checkpoint = if checkpoint == -1 then None else Some(checkpoint)
    level.bubblesUsed = int("bubblesUsed")
    level.totalTime = float("totalTime")
    level.pictureRotation = float("levelImageRotation")
    level.totalCollectibles = int("totalCollectibles")
    level.gameMode = GameMode.of(int("gameMode"))
    expect("key scores")
    expect("obj NSMutableDictionary 7")
    if int("NS.count") != level.scores.length then throw NotASavedGame("scores")
    for (score, mode) <- level.scores.zipWithIndex do
      expect(s"key NS.key.$mode")
      expect("str 1")
      expect(mode.toString)
      expect(s"key NS.object.$mode")
      read(score)

  private def read(score: Score): Unit =
    expect("obj Score 4")
    score.bestCollectiblesCaptured = int("bestCollectiblesCaptured")
    score.bestBubblesUsed = int("bestBubblesUsed")
    score.highScore = int("highScore")
    score.bestTime = float("bestTime")
