package whaley.core

import scala.collection.mutable.HashMap
import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** A step that a machine can take, by the names of its states and of what happens. */
final case class Way(machine: String, from: String, event: String, to: String)

/** Counts the steps that machines take. */
final class Tally extends Journal:
  private val counts: HashMap[Way, Int] = HashMap()

  override def note(machine: String, from: Any, event: Any, to: Any): Unit =
    val way = Way(machine, Machine.nameOf(from), Machine.nameOf(event), Machine.nameOf(to))
    counts(way) = count(way) + 1

  def count(way: Way): Int = counts.getOrElse(way, 0)
  def ways: Vector[Way] = counts.keys.toVector

/** A machine with states and events of every kind, chosen so that every way of the machine is taken by some of them. */
final class Sampled[State, Event](machine: Machine[State, Event], states: Vector[State], events: Vector[Event]):
  def name: String = machine.name

  val ways: Vector[Way] =
    val all = for state <- states; event <- events if machine.allows(state, event) yield
      Way(machine.name, Machine.nameOf(state), Machine.nameOf(event), Machine.nameOf(machine.next(state, event)))
    all.distinct

/** All machines of the game. */
object Machines:
  private val somewhere = Point(100.0, 100.0)
  private val leap = Leap(100.0, 1.0)

  val Level: Sampled[Stage, StageEvent] = Sampled(StageMachine, Stage.values.toVector, StageEvent.values.toVector)
  val Whale: Sampled[Air, AirEvent] = Sampled(AirMachine,
    Vector(Air.Grounded(1), Air.Rising(leap, 3), Air.Sinking(leap, 1), Air.Falling(1)),
    Vector(AirEvent.ThrownUp(100.0), AirEvent.HitCeiling(110.0), AirEvent.HitCeiling(160.0), AirEvent.GotTo(100.0), AirEvent.GotTo(150.0),
      AirEvent.GotTo(191.0), AirEvent.TouchedGround, AirEvent.NearedGround, AirEvent.LostGround, AirEvent.Burnt))
  val Bubbles: Sampled[BubbleState, BubbleEvent] = Sampled(BubbleMachine,
    Vector(BubbleState.Growing(2), BubbleState.Resting(2), BubbleState.Resting(0), BubbleState.Held(2, somewhere), BubbleState.Held(0, somewhere),
      BubbleState.Burst),
    Vector(BubbleEvent.Grown, BubbleEvent.Grabbed(somewhere), BubbleEvent.Swollen, BubbleEvent.LetGo, BubbleEvent.Bounced, BubbleEvent.Swallowed,
      BubbleEvent.UsedUp, BubbleEvent.MadeRoom))
  val Flames: Sampled[Fire, FireEvent] = Sampled(FireMachine, Fire.values.toVector, FireEvent.values.toVector)
  val Menu: Sampled[Gesture, GestureEvent] =
    val touch = Touch(somewhere)
    val painting = Sprite(Director(Size(320.0, 568.0)))
    Sampled(GestureMachine,
      Vector(Gesture.Idle, Gesture.Pressing(1, touch), Gesture.Strayed(1), Gesture.Looking(painting)),
      Vector(GestureEvent.PressedPicture(1, touch), GestureEvent.PressedWall, GestureEvent.MovedOnPicture(touch), GestureEvent.MovedOff,
        GestureEvent.Opened(painting), GestureEvent.Lifted, GestureEvent.PressedPainting))
  val Window: Sampled[WindowState, WindowEvent] = Sampled(WindowMachine, WindowState.values.toVector, WindowEvent.values.toVector)

  /** Those that the original has as well, in flags. */
  val OfTheGame: Vector[Sampled[?, ?]] = Vector(Level, Whale, Bubbles, Flames, Menu)
