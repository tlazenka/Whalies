package whaley.core

import whaley.cocos.*

/** The rows of whaley-expressions.png, in their order. Each holds three times nine faces, one bank for each frame of the
  * whale's animation, looking nine ways from the top left to the bottom right.
  */
enum Face:
  case Neutral, Pensive, Alarmed, Relief, Happy, Playful, Relaxed, Whistle, TongueOut, EyeRoll, Exasperated

/** The face to show, and which way it looks, 4 being straight ahead. */
final case class Expression(face: Face, gaze: Int = 4)

/** What the whale thinks of it all. It watches the level's rules from outside, sixty times a second, and never changes
  * them. The counterpart of the C look's WhaleyExpressionPolicy.h.
  */
final class WhaleFace(start: Point):
  private var mind = Mind(Some(start))
  private var shown = Expression(Face.Neutral)

  def expression: Expression = shown

  /** The rules have run once more. */
  def watch(game: GameLayer): Unit =
    if game.stage.isDead || game.stage.hasWon then
      mind = Mind(None)
      shown = Expression(if game.stage.isDead then Face.Exasperated else Face.Happy)
    else shown = mind.think(game)

/** A flame or a coin the whale may look at. The nearest danger comes before anything else, then other flames on its way, then
  * coins.
  */
private final case class Sight(interest: Interest, id: Int, at: Point, distance: Double, score: Double):
  def isCoin: Boolean = interest == Interest.Coin
  def isSameAs(other: Sight): Boolean = isCoin == other.isCoin && id == other.id
  def isBefore(other: Sight): Boolean =
    if interest != other.interest then interest.ordinal < other.interest.ordinal
    else score < other.score || (score == other.score && id < other.id)

private enum Interest:
  case Danger, Flame, Coin

/** A face the whale makes for a while. Another one takes its place if it has at least the same weight. */
private final case class Reaction(face: Face, weight: Int, since: Int, until: Int)

/** After a close call the whale is relieved, but only once it has been safe for a while. */
private enum Nerves:
  case Steady
  case Shaken(safeTicks: Int)

/** How often something has happened in a row, up to three times, and when it last did. */
private final case class Streak(count: Int, last: Int)

/** A push from a side. Resting against one bubble is one push, not sixty a second. */
private final case class Push(streak: Int, last: Int, side: Int, bubble: Int)

/** What it has in mind between two deaths. */
private final class Mind(start: Option[Point]):
  import Mind.*

  private var tick = 0
  private var previous = start
  private var target: Option[Sight] = None
  private var targetSince = 0
  private var reaction: Option[Reaction] = None
  private var nerves: Nerves = Nerves.Steady
  private var idleTicks = 0
  private var coins: Option[Streak] = None
  private var jumps: Option[Streak] = None
  private var push: Option[Push] = None

  def think(game: GameLayer): Expression =
    val center = game.whale.middle
    val before = previous.getOrElse(center)
    val motion = center - before
    val isGrounded = game.whale.air.isGrounded
    val facesLeft = game.sprite.flipX
    val news = game.news
    previous = Some(center)
    tick += 1
    reaction = reaction.filter(it => tick < it.until)
    if isGrounded then jumps = None

    val burning = game.flames.filter(flame => flame.isBurning)
    val nearest = burning.foldLeft(Double.PositiveInfinity)((least, flame) =>
      math.min(least, Helpers.distanceSquared(flame.position, center)))
    if burning.exists(flame => isClose(flame.position, center) && !isClose(flame.position, before)) then
      nerves = nerves match
        case Nerves.Steady => Nerves.Shaken(0)
        case shaken => shaken

    val isUrgent = lookAround(game, center, motion, facesLeft)
    if isUrgent then reaction = None
    calmDown(isSafe = !isUrgent && nearest > 64.0 * 64.0, isUrgent)
    if news.coins > 0 then enjoyCoins(news.coins, isUrgent)
    if news.contacts.nonEmpty then feelBubbles(news.contacts, isUrgent)

    val isIdle = isGrounded && isStill(motion) && news.contacts.isEmpty && news.coins == 0 && !isUrgent && nearest > 96.0 * 96.0
    idleTicks = if isIdle then math.min(300, idleTicks + 1) else 0
    val face =
      if isUrgent then Face.Alarmed
      else if reaction.nonEmpty then reaction.get.face
      else if idleTicks >= 300 then Face.Whistle
      else if idleTicks >= 180 then Face.Relaxed
      else if target.nonEmpty then Face.Pensive
      else Face.Neutral
    Expression(face, gaze(face, center, facesLeft))

  private def gaze(face: Face, center: Point, facesLeft: Boolean): Int = (face, target) match
    case (Face.EyeRoll, _) =>
      // left, up, and round again
      val roll = Vector(3, 0, 1, 2, 5, 4)
      roll(math.min(5, (tick - reaction.get.since) / 6))
    case (_, Some(sight)) =>
      val dx = sight.at.x - center.x
      val x = if facesLeft then -dx else dx
      val y = sight.at.y - center.y
      val across = if x < -8.0 then 0 else if x > 8.0 then 2 else 1
      val down = if y > 8.0 then 0 else if y < -8.0 then 2 else 1
      down * 3 + across
    case (_, None) => 4

  /** Chooses what to look at. Whether that is a danger. */
  private def lookAround(game: GameLayer, center: Point, motion: Point, facesLeft: Boolean): Boolean =
    val dangers =
      for
        (flame, i) <- game.flames.zipWithIndex if flame.isBurning
        sight <- sightOfFlame(i, flame.position, center, motion)
      yield sight
    val treats =
      for
        coin <- game.coinsLeft
        sight <- sightOfCoin(coin.number, coin.position, center, motion, facesLeft)
      yield sight
    val sights = (dangers ++ treats).filter(sight => sight.distance <= 200.0 * 200.0)
    val best = sights.filter(sight => sight.distance <= 160.0 * 160.0).reduceOption((a, b) => if b.isBefore(a) then b else a)
    val current = sights.find(sight => target.exists(it => it.isSameAs(sight)))
    val isUrgent = best.exists(sight => sight.interest == Interest.Danger)

    val chosen = (current, best) match
      case (Some(now), Some(better)) if isUrgent && now.interest != Interest.Danger => best
      case (Some(now), Some(better)) if tick - targetSince >= 18 && isWorthALook(better, now) => best
      case (Some(_), _) => current
      case (None, _) => best
    if chosen.nonEmpty && !target.exists(it => it.isSameAs(chosen.get)) then targetSince = tick
    target = chosen
    isUrgent

  private def react(face: Face, weight: Int, ticks: Int): Unit =
    if reaction.forall(it => weight >= it.weight) then reaction = Some(Reaction(face, weight, tick, tick + ticks))

  private def calmDown(isSafe: Boolean, isUrgent: Boolean): Unit = nerves match
    case Nerves.Steady => ()
    case Nerves.Shaken(safeTicks) if isSafe && safeTicks + 1 >= 12 =>
      react(Face.Relief, 80, 48)
      nerves = Nerves.Steady
    case Nerves.Shaken(safeTicks) => nerves = Nerves.Shaken(if isSafe then safeTicks + 1 else 0)

  /** One more, or `count` more, if the last was no longer ago than `within`. */
  private def goOn(streak: Option[Streak], count: Int, within: Int): Streak =
    val before = streak.filter(it => tick - it.last <= within).fold(0)(it => it.count)
    Streak(math.min(3, before + count), tick)

  private def enjoyCoins(count: Int, isUrgent: Boolean): Unit =
    val streak = goOn(coins, count, 90)
    coins = Some(streak)
    if !isUrgent then
      streak.count match
        case 1 => react(Face.Happy, 40, 36)
        case 2 => react(Face.Playful, 45, 36)
        case _ => react(Face.Happy, 55, 54)

  private def feelBubbles(contacts: Vector[Contact], isUrgent: Boolean): Unit =
    val jumped = contacts.count(contact => contact.isJump)
    if jumped > 0 then
      val streak = goOn(jumps, jumped, 120)
      jumps = Some(streak)
      if !isUrgent then
        streak.count match
          case 1 => react(Face.Happy, 40, 24)
          case 2 => react(Face.TongueOut, 40, 30)
          case _ => react(Face.Playful, 50, 27)
    for contact <- contacts.find(contact => !contact.isJump) do
      if push.forall(it => it.bubble != contact.bubble || tick - it.last >= 18) then
        val isOtherSide = push.exists(it => tick - it.last <= 90 && it.side != contact.side)
        val streak = if isOtherSide then math.min(3, push.get.streak + 1) else 1
        push = Some(Push(streak, tick, contact.side, contact.bubble))
        if !isUrgent then
          streak match
            case 1 => react(Face.TongueOut, 40, 24)
            case 2 => react(Face.EyeRoll, 60, 36)
            case _ => react(Face.Exasperated, 70, 42)

private object Mind:
  private def isClose(flame: Point, whale: Point): Boolean = Helpers.distanceSquared(flame, whale) <= 36.0 * 36.0
  private def isStill(motion: Point): Boolean = motion.x * motion.x + motion.y * motion.y <= 0.01 * 0.01

  /** Something else has to be a good deal more interesting. */
  private def isWorthALook(other: Sight, now: Sight): Boolean =
    other.interest.ordinal < now.interest.ordinal || (other.interest == now.interest && other.score < now.score * 0.64)

  /** How near the whale will come to the flame in the next 18 frames if it goes on like this. */
  private def sightOfFlame(id: Int, at: Point, center: Point, motion: Point): Option[Sight] =
    val distance = Helpers.distanceSquared(at, center)
    val x = motion.x * 18.0
    val y = motion.y * 18.0
    val length = x * x + y * y
    val along = if length > 0.0 then ((at.x - center.x) * x + (at.y - center.y) * y) / length else 0.0
    val t = math.max(0.0, math.min(1.0, along))
    val score = Helpers.distanceSquared(at, Point(center.x + x * t, center.y + y * t))
    val isDanger = score <= 40.0 * 40.0 && distance <= 96.0 * 96.0
    if score > 96.0 * 96.0 then None
    else Some(Sight(if isDanger then Interest.Danger else Interest.Flame, id, at, distance, score))

  /** Coins behind the whale do not count. */
  private def sightOfCoin(id: Int, at: Point, center: Point, motion: Point, facesLeft: Boolean): Option[Sight] =
    val x = if !isStill(motion) then motion.x else if facesLeft then -1.0 else 1.0
    val y = if !isStill(motion) then motion.y else 0.0
    val dot = (at.x - center.x) * x + (at.y - center.y) * y
    val distance = Helpers.distanceSquared(at, center)
    if dot < -24.0 * math.sqrt(x * x + y * y) then None else Some(Sight(Interest.Coin, id, at, distance, distance))
