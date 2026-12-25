package whaley.core

import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** When a flame burns: always, or in turns of two seconds with others. */
enum Burns:
  case Always, Odd, Even

object Burns:
  /** The original gives them numbers, and so do its maps. */
  def of(phase: Int): Burns = phase match
    case 180 => Odd
    case 0 => Even
    case _ => Always

/** What a flame is doing. It only burns the whale while it is `Burning`. */
enum Fire:
  case Out, Kindling, Burning, Fading

enum FireEvent:
  case TurnBegan, Kindled, TurnEnded, Faded

object FireMachine extends Machine[Fire, FireEvent]:
  import Fire.*, FireEvent.*

  override val name: String = "Fire"

  override val table: PartialFunction[(Fire, FireEvent), Fire] =
    case (Out, TurnBegan) => Kindling
    case (Kindling, Kindled) => Burning
    case (Burning, TurnEnded) => Fading
    case (Fading, Faded) => Out
    // The first turn of all: the flames whose turn it is not are told so, and are out already.
    case (Out, TurnEnded) => Fading

    // A turn lasts two seconds and getting bright a quarter of one, so there is no more to it as long as the display keeps up.
    // When it stalls for seconds, turns overlap. A flame may then have faded when it is kindled, and burn although it looks out.
    case (Kindling, TurnEnded) => Fading
    case (Fading, Kindled) => Burning
    case (Burning, TurnBegan | Kindled | Faded) => Burning
    case (Fading, TurnBegan) => Kindling
    case (Kindling, Faded) => Kindling

/** Hazard.m: a flame, which turns by thirty degrees every half second. */
final class Flame(director: Director, image: Texture, val burns: Burns, index: Int, journal: Journal) extends Sprite(director):
  import FireEvent.*

  private var now = if burns == Burns.Always then Fire.Burning else Fire.Out

  show(image.whole)
  role = Some(Part.Flame(index))
  opacity = if now == Fire.Burning then Flame.Opaque else Flame.Dimmed
  color = if now == Fire.Burning then Color.White else Color.Black
  run((Change.Wait.over(0.5) andThen Change.RotateBy(30.0f).over(0.0)).forever)

  def fire: Fire = now
  def isBurning: Boolean = now == Fire.Burning
  def circle: Circle = Helpers.circle(this)

  private def happen(event: FireEvent): Unit = now = journal.next(FireMachine, now, event)

  /** It takes a quarter of a second to come up, and burns nothing before that. */
  def kindle(): Unit =
    happen(TurnBegan)
    color = Color.White
    run(Change.FadeTo(Flame.Opaque).over(0.25) andThen Action.Call(() => happen(Kindled)))

  /** It burns nothing as soon as it begins to fade. */
  def fade(): Unit =
    run(Action.Call(() => happen(TurnEnded))
      andThen Change.FadeTo(Flame.Dimmed).over(0.25)
      andThen Action.Call(() => goOut()))

  private def goOut(): Unit =
    happen(Faded)
    color = Color.Black

object Flame:
  private val Dimmed = 100
  private val Opaque = 230
