package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** Shows the state machines at work: which ways they have just taken, and with `StateView.describe` what everything on screen is
  * doing.
  */
final class StateView extends Journal:
  /** What has happened since somebody looked, and to how many things: flames take their turns together. */
  private val taken: ArrayBuffer[(String, Int)] = ArrayBuffer()

  override def note(machine: String, from: Any, event: Any, to: Any): Unit =
    val before = Machine.nameOf(from)
    val after = Machine.nameOf(to)
    // A whale that jumps takes a way back to the same state in every frame.
    if before != after then
      val way = s"$machine: $before --${Machine.nameOf(event)}--> $after"
      val place = taken.indexWhere((known, _) => known == way)
      if place < 0 then taken += ((way, 1))
      else taken(place) = (way, taken(place)._2 + 1)

  /** The ways that were taken since the last time. */
  def news(): Vector[String] =
    val lines = taken.toVector.map((way, times) => if times == 1 then way else s"$way, $times times")
    taken.clear()
    lines

object StateView:
  def describe(app: WhaleyApp): Vector[String] = app.scenesOnScreen.flatMap:
    case menu: MainMenu => Vector(s"Menu: ${Machine.nameOf(menu.gesture)}")
    case level: LevelScene => describe(level.game)
    case _ => Vector()

  private def describe(game: GameLayer): Vector[String] = Vector(
    s"Level ${game.level.number}: ${game.stage}",
    s"Finger: ${game.finger}",
    s"Whale: ${game.whale.air}, ${game.whale.sideways}",
    s"Bubbles: ${count(game.bubbles.map(bubble => bubble.state))}",
    s"Flames: ${count(game.flames.map(flame => flame.fire))}")

  /** "3 Resting, 1 Held" */
  private def count(states: Vector[Any]): String =
    val names = states.map(state => Machine.nameOf(state))
    names.distinct.sorted.map(name => s"${names.count(other => other == name)} $name").mkString(", ")
