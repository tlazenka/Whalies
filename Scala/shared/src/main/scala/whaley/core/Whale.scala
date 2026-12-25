package whaley.core

import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** A jump: how high the whale was when it was thrown up, and how much of the usual 90 points there is room for. */
final case class Leap(from: Double, room: Double)

/** What the whale does up and down. Speeds are points in a frame. */
enum Air:
  /** It lies on the ground, which it has found no further than `reach` below. */
  case Grounded(reach: Int)
  /** On its way up after a bounce. */
  case Rising(leap: Leap, speed: Int)
  /** On its way down from there, at the same speeds the other way round. */
  case Sinking(leap: Leap, speed: Int)
  case Falling(speed: Int)

  def isGrounded: Boolean = this match
    case Grounded(_) => true
    case _ => false
  def isRising: Boolean = this match
    case Rising(_, _) => true
    case _ => false

  /** How far it goes in a frame, or looks down for the ground. */
  def stride: Int = this match
    case Grounded(reach) => reach
    case Rising(_, speed) => speed
    case Sinking(_, speed) => speed
    case Falling(speed) => speed

enum AirEvent:
  /** By a bubble, from this height. */
  case ThrownUp(from: Double)
  /** There is no room above it. */
  case HitCeiling(at: Double)
  /** A jump has got to this height. */
  case GotTo(height: Double)
  /** The ground carries it. */
  case TouchedGround
  /** The ground is closer than the next step, but the whale does not lie on it yet. */
  case NearedGround
  /** There is nothing below it. */
  case LostGround
  case Burnt

object AirMachine extends Machine[Air, AirEvent]:
  import Air.*, AirEvent.*

  override val name: String = "Air"

  override val table: PartialFunction[(Air, AirEvent), Air] =
    case (_, ThrownUp(from)) => Rising(Leap(from, room = 1.0), 3)

    // Under a ceiling the whale turns, and the lower that is, the sooner it is down again. A low one ends the jump.
    case (Rising(leap, _), HitCeiling(at)) =>
      val room = (at - leap.from) / 90.0
      if room < 1.0 / 3.0 then Falling(1) else Sinking(leap.copy(room = room), 1)

    case (Rising(leap, _), GotTo(height)) =>
      speedAt(leap, height) match
        case Some(speed) => Rising(leap, speed)
        case None => Sinking(leap, 1)
    case (Sinking(leap, speed), GotTo(height)) if height <= leap.from => Falling(speed)
    case (Sinking(leap, _), GotTo(height)) => Sinking(leap, speedAt(leap, height).getOrElse(1))

    case (Sinking(_, speed), TouchedGround) => Grounded(speed)
    case (Falling(speed), TouchedGround) => Grounded(speed)
    case (Sinking(_, speed), NearedGround) => Falling(speed)
    case (Falling(speed), NearedGround) => Falling(speed)
    case (Grounded(_) | Falling(_), LostGround) => Falling(1)

    case (Grounded(_), Burnt) => Grounded(1)
    case (_, Burnt) => Falling(1)

  /** A jump has no formula, but a list: three points a frame at first, then two, then one, and at the top nothing. */
  private def speedAt(leap: Leap, height: Double): Option[Int] =
    val high = height - leap.from
    if high <= 45.0 * leap.room then Some(3)
    else if high <= 75.0 * leap.room || (high <= 87.0 * leap.room && leap.room >= 4.0 / 5.0) then Some(2)
    else if high <= 90.0 * leap.room then Some(1)
    else None

/** What it does to the side: it goes there, up to `step` points in a frame, until something stops it. */
enum Sideways:
  case Still
  case Towards(x: Double, step: Int)

  /** In the air, and when it is burnt, it is slower than on the ground. */
  def slowed: Sideways = this match
    case Still => Still
    case Towards(x, _) => Towards(x, 2)

  /** A whale that lands has got where it wanted. That takes it a step further, or back. */
  def landed(middle: Double): Sideways = this match
    case Still => Still
    case Towards(_, _) => Towards(middle, 3)

/** The whale as the rules know it: where its bottom left corner is, and what it is doing. */
final case class Whale(at: Point, air: Air, sideways: Sideways):
  def middle: Point = Point(at.x + Whale.Side / 2.0, at.y + Whale.Side / 2.0)
  def bounds: Rect = Rect(at.x, at.y, Whale.Side, Whale.Side)

object Whale:
  val Side: Double = 32.0

/** What a whale can do in a level. These are functions from one whale to the next. For the same ones, Idris/src/Whale/Moves.idr has a
  * proof that they take no whale into a wall.
  */
final class Moves(map: LevelMap, isUnderWater: Boolean, journal: Journal):
  import Air.*, AirEvent.*, Sideways.*

  private def after(air: Air, event: AirEvent): Air = journal.next(AirMachine, air, event)

  private def isFree(at: Point, dx: Int, dy: Int): Boolean = !map.isAt(at, map.wall, dx, dy)
  private def isOnLedge(at: Point): Boolean = map.isAt(at, map.ground, 0, 0)
  /** Is there something within so many points below that carries a whale? */
  private def isCarried(at: Point, reach: Int): Boolean = isOnLedge(at) || !isFree(at, 0, -reach)

  def start(at: Point): Whale =
    Whale(at, if isCarried(at, 1) && map.isLevelWithTile(at.y) then Grounded(1) else Falling(1), Still)

  /** One frame. A dead whale goes on falling, but does not move to the side in the air. */
  def oneFrame(whale: Whale, isDead: Boolean): Whale =
    val isStiff = isDead && !whale.air.isGrounded
    offLedge(upOrDown(if isStiff then whale else sidewards(whale), whale.middle.x))

  /** Towards where it wants to be, as far as its speed and the walls allow. */
  private def sidewards(whale: Whale): Whale = whale.sideways match
    case Still => whale
    case Towards(target, step) =>
      val way = target - whale.middle.x
      val direction = if way > 0.0 then 1 else -1
      val moved = (1 to step).reverse.find(dx => isFree(whale.at, direction * dx, 0)).fold(0)(dx => direction * dx)
      val x = whale.at.x + moved
      val rightmost = map.width - Whale.Side
      val isInside = x >= 0.0 && x <= rightmost && whale.at.y >= 0.0 && whale.at.y <= map.height - Whale.Side
      val isThere = math.abs(way) < step || x == rightmost || x == 0.0
      whale.copy(at = if isInside then Point(x, whale.at.y) else whale.at,
        sideways = if moved == 0 || !isInside || isThere then Still else whale.sideways)

  /** `middle` is where the whale's middle was when the frame began. */
  private def upOrDown(whale: Whale, middle: Double): Whale = whale.air match
    case Grounded(_) => whale
    case Rising(_, speed) if isUnderCeiling(whale.at, speed) =>
      move(whale, after(whale.air, HitCeiling(whale.at.y)), middle)
    case air => move(whale, air, middle)

  private def isUnderCeiling(at: Point, speed: Int): Boolean =
    at.y + map.tiles.tileHeight >= map.height || !isFree(at, 0, speed)

  private def move(whale: Whale, air: Air, middle: Double): Whale =
    val now = settled(air)
    val step = now match
      case Rising(_, speed) => speed
      case _ => -now.stride
    val at = if isFree(whale.at, 0, step) then Point(whale.at.x, whale.at.y + step) else whale.at
    val moved = now match
      case Falling(_) => now
      case _ => after(now, GotTo(at.y))
    val isLanding = !moved.isRising && isCarried(at, moved.stride)
    if isLanding && map.isLevelWithTile(at.y) then Whale(at, after(moved, TouchedGround), whale.sideways.landed(middle))
    else Whale(at, if isLanding then after(moved, NearedGround) else moved, whale.sideways.slowed)

  /** Falling is slow, and under water everything is, where jumps go only half as high. */
  private def settled(air: Air): Air = air match
    case Rising(leap, _) if isUnderWater => Rising(leap.copy(room = 0.5), 1)
    case Sinking(leap, _) if isUnderWater => Sinking(leap.copy(room = 0.5), 1)
    case Falling(_) => Falling(1)
    case _ => air

  private def offLedge(whale: Whale): Whale = whale.air match
    case Grounded(_) | Falling(_) if !isCarried(whale.at, whale.air.stride) =>
      whale.copy(air = after(whale.air, LostGround), sideways = Still)
    case _ => whale

  /** By the top of a bubble: up, and to the side unless it was right in the middle. */
  def thrownUp(whale: Whale, bubble: Circle): Whale =
    val middle = whale.middle.x
    val isAside = math.abs(middle - bubble.middle.x) >= bubble.radius / 2.0
    val leap = map.tiles.tileWidth * 3.0 / 2.0
    val target = if bubble.middle.x < middle then middle + leap else middle - leap
    whale.copy(air = after(whale.air, ThrownUp(whale.at.y)), sideways = if isAside then Towards(target, 3) else Still)

  /** By the rest of it: to the side, as far as it goes. */
  def pushed(whale: Whale, bubble: Circle): Whale =
    whale.copy(sideways = Towards(if bubble.middle.x < whale.middle.x then map.width - Whale.Side else 0.0, 3))

  def burnt(whale: Whale): Whale = whale.copy(air = after(whale.air, Burnt), sideways = whale.sideways.slowed)
