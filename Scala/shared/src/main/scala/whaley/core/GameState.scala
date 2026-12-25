package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*

/** What the menu chose, and which scores a level keeps: NormalBubble, ExtraBounce and InfiniteBubble. */
enum GameMode(val number: Int):
  case Normal extends GameMode(0)
  case ExtraBounce extends GameMode(1)
  case Infinite extends GameMode(2)
  /** A saved game may say anything. */
  case Unknown(other: Int) extends GameMode(other)

object GameMode:
  def of(number: Int): GameMode = number match
    case 0 => Normal
    case 1 => ExtraBounce
    case 2 => Infinite
    case _ => Unknown(number)

/** Score.m. Until there is one, the best time is the largest number there is. */
final class Score:
  var bestCollectiblesCaptured: Int = 0
  var bestBubblesUsed: Int = Int.MaxValue
  var bestTime: Double = Double.MaxValue
  var highScore: Int = 0

/** Level.m: how far the player is in one level. */
final class Level(val number: Int):
  /** The coins taken, in the order they were. */
  val captured: ArrayBuffer[Int] = ArrayBuffer()
  /** The coin the level is taken up at. */
  var checkpoint: Option[Int] = None
  var bubblesUsed: Int = 0
  var totalTime: Double = 0.0
  var totalCollectibles: Int = 0
  /** How crooked its picture hangs on the menu's wall. */
  var pictureRotation: Double = 0.0
  var gameMode: GameMode = GameMode.Normal
  /** One for each mode. */
  val scores: Vector[Score] = Vector.fill(3)(Score())

  /** From its beginning again. */
  def forgetProgress(): Unit =
    captured.clear()
    checkpoint = None
    totalTime = 0.0
    bubblesUsed = 0

  /** What it would be worth if it were over now. */
  def worth: Int = (totalCollectibles * 100 + 5000 / (bubblesUsed + 1) + 30000.0 / (totalTime + 0.1)).toInt

/** GameState.m: everything that is saved. */
final class GameState:
  var levelsAchieved: Int = 1
  var hasExtraBounce: Boolean = true
  var transparentCredits: Boolean = false
  /** The letters of the menu's title that have turned to dust. */
  val poppedLetters: Array[Boolean] = new Array[Boolean](10)
  /** 101 of them, as in the original, which has six. */
  val levels: Vector[Level] = Vector.tabulate(GameState.MaxLevels)(i => Level(i + 1))

  /** The game was won: another title, another tune, and bubbles without end. */
  def isFinished: Boolean = levelsAchieved > GameState.NumLevels

  /** How a level begins that is chosen now. */
  def gameMode: GameMode =
    if hasExtraBounce then GameMode.ExtraBounce else if isFinished then GameMode.Infinite else GameMode.Normal

object GameState:
  val NumLevels: Int = 6
  val MaxLevels: Int = 101

  /** A fresh install. */
  def fresh(random: Random): GameState =
    val state = GameState()
    for level <- state.levels do
      randomPictureAngle(random) // The original draws the angle twice.
      level.pictureRotation = randomPictureAngle(random)
    state

  /** +[Helpers getRandomLevelImageAngle]: straight half the time, and otherwise up to three degrees either way. */
  def randomPictureAngle(random: Random): Double =
    if random.random() % 2 == 0 then 0.0
    else
      val angle = (random.random() % 3 + 1).toDouble
      if random.random() % 2 == 1 then -angle else angle
