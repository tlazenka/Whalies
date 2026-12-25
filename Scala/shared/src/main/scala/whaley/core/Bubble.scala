package whaley.core

import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** What a bubble is doing. It throws the whale up so many `bounces` more. */
enum BubbleState:
  /** It comes up under the whale, and nothing can touch it yet. */
  case Growing(bounces: Int)
  case Resting(bounces: Int)
  /** A finger has hold of it, `grip` away from its middle, as if it were at its full size already. */
  case Held(bounces: Int, grip: Point)
  case Burst

enum BubbleEvent:
  case Grown
  case Grabbed(grip: Point)
  /** A tenth of a second after a finger has got hold of it, it is at its full size. */
  case Swollen
  case LetGo
  /** It has thrown the whale up, or pushed it. */
  case Bounced
  /** It is right in the middle of the whale. */
  case Swallowed
  /** It has bounced for the last time. */
  case UsedUp
  /** There cannot be more than 500, and it is the oldest. */
  case MadeRoom

object BubbleMachine extends Machine[BubbleState, BubbleEvent]:
  import BubbleState.*, BubbleEvent.*

  override val name: String = "Bubble"

  override val table: PartialFunction[(BubbleState, BubbleEvent), BubbleState] =
    case (Growing(bounces), Grown) => Resting(bounces)

    case (Resting(bounces), Grabbed(grip)) => Held(bounces, grip)
    case (Held(bounces, _), LetGo) => Resting(bounces)
    case (held @ Held(_, _), Swollen) => held
    // A tap: it was let go before it had swollen.
    case (Resting(_), Swollen) => Burst

    case (Resting(bounces), Bounced) => Resting(bounces - 1)
    case (Held(bounces, grip), Bounced) => Held(bounces - 1, grip)
    case (Resting(0) | Held(0, _), UsedUp) => Burst

    case (Resting(_) | Held(_, _), Swallowed) => Burst
    case (Growing(_) | Resting(_) | Held(_, _), MadeRoom) => Burst

/** Projectile.m: a bubble. */
final class Bubble(director: Director, image: Texture, val number: Int, first: BubbleState, journal: Journal) extends Sprite(director):
  import BubbleState.*, BubbleEvent.*

  private var now: BubbleState = first

  show(image.whole)
  scale = Bubble.SmallSize.toFloat

  def state: BubbleState = now
  def circle: Circle = Helpers.circle(this)
  def isGrowing: Boolean = now match
    case Growing(_) => true
    case _ => false
  def isResting: Boolean = now match
    case Resting(_) => true
    case _ => false
  def isHeld: Boolean = now match
    case Held(_, _) => true
    case _ => false
  def isUsedUp: Boolean = now match
    case Resting(0) | Held(0, _) => true
    case _ => false

  def happen(event: BubbleEvent): Unit =
    now = journal.next(BubbleMachine, now, event)
    now match
      case Resting(2) | Held(2, _) if event == Bounced => color = Palette.Magenta
      case Resting(1) | Held(1, _) if event == Bounced => color = Palette.Red
      case _ => ()

  /** It comes up, and then goes where it is to be. It is not there before that, unless this has to be at once. */
  def grow(to: Point, isAtOnce: Boolean): Unit =
    val comeUp = Change.ScaleTo(Bubble.SmallSize.toFloat).over(Bubble.Tenth)
    if isAtOnce then
      run(comeUp)
      position = to
      happen(Grown)
    else run(comeUp andThen Change.MoveTo(to).over(Bubble.Tenth) andThen Action.Call(() => happen(Grown)))

  /** It swells around the finger. `whenSwollen` is told. */
  def grab(finger: Point, whenSwollen: () => Unit): Unit =
    val grip = Point((finger.x - position.x) / Bubble.SmallSize, (finger.y - position.y) / Bubble.SmallSize)
    happen(Grabbed(grip))
    run(Change.MoveTo(finger - grip).over(Bubble.Tenth))
    run(Change.ScaleTo(1.0f).over(Bubble.Tenth) andThen Action.Call(whenSwollen))

  /** It goes where the finger goes. */
  def carry(finger: Point): Unit = now match
    case Held(_, grip) => position = finger - grip
    case _ => ()

  /** It shrinks to where the finger is. */
  def letGo(): Unit = now match
    case Held(_, grip) =>
      run(Change.MoveTo(position + grip * (1.0 - Bubble.SmallSize)).over(Bubble.Tenth))
      happen(LetGo)
      run(Change.ScaleTo(Bubble.SmallSize.toFloat).over(Bubble.Tenth))
    case _ => ()

object Bubble:
  val SmallSize: Double = 44.0 / 128.0
  /** Whatever happens to a bubble takes a tenth of a second, in single precision. */
  val Tenth: Double = 0.1f.toDouble
