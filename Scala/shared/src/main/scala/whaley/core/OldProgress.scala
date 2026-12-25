package whaley.core

import whaley.cocos.*

/** The progress this port kept before it had the original's saved game, as the same thing now. The text was
  *
  *   whaley-progress|1
  *   <levels achieved>|<extra bounce: true or false>|<invincible: true or false>
  *   whaley-checkpoint|1|<level>|<Normal, ExtraBounce or Infinite>|<last coin>|<sixtieths of a second>|<bubbles>|<coins>
  *
  * with one line of the last kind for each level that was left at a coin.
  */
final case class OldProgress(savedGame: String, isInvincible: Boolean)

object OldProgress:
  private final case class Settings(achieved: Int, hasExtraBounce: Boolean, isInvincible: Boolean)
  private final case class Checkpoint(level: Int, mode: GameMode, last: Int, ticks: Int, bubbles: Int, coins: Vector[Int])

  /** Nothing unless the text is one of those. */
  def read(text: String): Option[OldProgress] = split(text, "\n") match
    case "whaley-progress|1" +: settings +: checkpoints =>
      for
        settings <- readSettings(settings)
        checkpoints <- all(checkpoints.map(line => readCheckpoint(line)))
      yield OldProgress(SavedGame.write(stateOf(settings, checkpoints)), settings.isInvincible)
    case _ => None

  private def stateOf(settings: Settings, checkpoints: Vector[Checkpoint]): GameState =
    val state = GameState.fresh(Random())
    // A level that was begun can be gone on with from the menu.
    state.levelsAchieved = checkpoints.foldLeft(settings.achieved)((achieved, checkpoint) => math.max(achieved, checkpoint.level))
    state.hasExtraBounce = settings.hasExtraBounce
    for checkpoint <- checkpoints do
      val level = state.levels(checkpoint.level - 1)
      checkpoint.coins.foreach(coin => level.captured += coin)
      level.checkpoint = Some(checkpoint.last)
      level.gameMode = checkpoint.mode
      level.totalTime = checkpoint.ticks / 60.0
      level.bubblesUsed = checkpoint.bubbles
    state

  private def readSettings(line: String): Option[Settings] = split(line, "|") match
    case Vector(achieved, extraBounce, invincible) =>
      for
        achieved <- number(achieved, GameState.NumLevels + 1).filter(value => value >= 1)
        hasExtraBounce <- flag(extraBounce)
        isInvincible <- flag(invincible)
      yield Settings(achieved, hasExtraBounce, isInvincible)
    case _ => None

  private def readCheckpoint(line: String): Option[Checkpoint] = split(line, "|") match
    case Vector("whaley-checkpoint", "1", level, mode, last, ticks, bubbles, coins) =>
      for
        level <- number(level, GameState.NumLevels).filter(value => value >= 1)
        mode <- readMode(mode)
        last <- number(last, 511)
        ticks <- number(ticks, 1000000000)
        bubbles <- number(bubbles, 1000000000)
        coins <- all(split(coins, ",").map(coin => number(coin, 511)))
        if coins.contains(last)
      yield Checkpoint(level, mode, last, ticks, bubbles, coins)
    case _ => None

  private def readMode(name: String): Option[GameMode] = name match
    case "Normal" => Some(GameMode.Normal)
    case "ExtraBounce" => Some(GameMode.ExtraBounce)
    case "Infinite" => Some(GameMode.Infinite)
    case _ => None

  private def flag(text: String): Option[Boolean] = text match
    case "true" => Some(true)
    case "false" => Some(false)
    case _ => None

  /** From 0 to the limit, in digits only. */
  private def number(text: String, limit: Int): Option[Int] =
    if text.forall(digit => digit >= '0' && digit <= '9') then text.toIntOption.filter(value => value <= limit) else None

  /** All of them, or nothing. */
  private def all[A](items: Vector[Option[A]]): Option[Vector[A]] =
    if items.forall(item => item.nonEmpty) then Some(items.flatten) else None

  /** With empty parts, wherever they are. */
  private def split(text: String, mark: String): Vector[String] = text.split(java.util.regex.Pattern.quote(mark), -1).toVector
