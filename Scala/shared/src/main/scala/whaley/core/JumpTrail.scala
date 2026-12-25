package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*

/** A ledge that holds water. */
private final case class Ledge(left: Double, right: Double, y: Double)

private object Ledge:
  /** The bottom edge of a ground tile and the top edge of a wall with no wall on it, from the highest to the lowest;
    * neighbours make one ledge.
    */
  def of(map: LevelMap): Vector[Ledge] =
    val columns = map.tiles.width
    val rows = map.tiles.height
    /** Rows count from the bottom here. Beyond the map there is nothing. */
    def cell(x: Int, y: Int): Int = if y >= 0 && y < rows then map.cells((rows - 1 - y) * columns + x) else 0
    def isLedge(x: Int, y: Int): Boolean =
      cell(x, y) != map.wall && (cell(x, y) == map.ground || cell(x, y - 1) == map.wall)
    val out = ArrayBuffer[Ledge]()
    for y <- (0 to rows).reverse do
      var x = 0
      while x < columns do
        var end = x
        while end < columns && isLedge(end, y) do end += 1
        if end > x then
          out += Ledge(x.toDouble * map.tiles.tileWidth, end.toDouble * map.tiles.tileWidth, y.toDouble * map.tiles.tileHeight)
        x = end + 1
    out.toVector

/** What trails from a jump. */
private enum Trail:
  /** The whale has landed since its last bounce, or not bounced yet. */
  case Over
  /** It leaves something behind every few points of its way. `since` is how far it has come from the last time. */
  case Water(since: Double)
  case Rainbow(since: Double)

/** Three drops of water, or a piece of rainbow, across the whale's way where it was. `normal` is at right angles to the
  * way.
  */
private final class TrailSample(val at: Point, val normal: Point, val isRainbow: Boolean):
  var age: Double = 0.0
  /** Which of the drops have landed. */
  val landed: Array[Boolean] = new Array[Boolean](3)

  def lifetime: Double = if isRainbow then 0.30 else 0.75
  def isGone: Boolean = age >= lifetime || landed.forall(isDown => isDown)

  /** Where a drop starts from. They are spread over the whale's width. */
  def dropX(lane: Int): Double = math.floor(at.x + normal.x * offset(lane) + 0.5)
  def dropY(lane: Int): Double = at.y + normal.y * offset(lane)
  private def offset(lane: Int): Double =
    (lane.toDouble / 2.0 - 0.5) * (32.0 - 2.0 * math.abs(normal.x) - 3.0 * math.abs(normal.y))

private final class Puddle(val x: Double, val ledge: Ledge, var age: Double):
  var width: Double = 8.0

/** What trails from the whale's jumps: water, which falls and leaves puddles, and from every fourth jump a rainbow. It
  * watches the level's rules from outside. The counterpart of the C look's WhaleyJumpTrail.h.
  */
final class JumpTrail(game: GameLayer):
  private val ledges = Ledge.of(game.map)
  private val samples: ArrayBuffer[TrailSample] = ArrayBuffer()
  private val puddles: ArrayBuffer[Puddle] = ArrayBuffer()
  private var jumps = 0
  private var trail: Trail = Trail.Over
  private var previous: Option[Point] = None

  private def stop(): Unit =
    samples.clear()
    puddles.clear()
    trail = Trail.Over
    previous = None

  /** The rules have run once more. */
  def watch(isMotionReduced: Boolean): Unit =
    val at = game.whale.middle
    val seconds = game.news.seconds
    if game.stage.isDead || game.stage.hasWon || isMotionReduced then stop()
    else if seconds > 0.25 then
      stop()
      previous = Some(at)
    else if seconds > 0.0 then
      age(seconds)
      follow(at, seconds)
      previous = Some(at)

  private def age(seconds: Double): Unit =
    puddles.foreach(puddle => puddle.age += seconds)
    puddles.filterInPlace(puddle => puddle.age < 4.0)
    for sample <- samples do
      val before = sample.age
      sample.age += seconds
      land(sample, before)
    samples.filterInPlace(sample => !sample.isGone)

  private def follow(at: Point, seconds: Double): Unit =
    val from = previous.getOrElse(at)
    val dx = at.x - from.x
    val dy = at.y - from.y
    val way = math.sqrt(dx * dx + dy * dy)
    // Taken up at a coin, the whale leaves no line across the level.
    val isElsewhere = way > 96.0
    if isElsewhere then stop()
    val distance = if isElsewhere then 0.0 else way
    val normal = if distance > 1e-9 then Point(-dy / distance, dx / distance) else Point(-1.0, 0.0)
    val isAirborne = !game.whale.air.isGrounded
    if isAirborne && game.news.contacts.exists(contact => contact.isJump) then
      jumps = (jumps + 1) % 4
      trail = if jumps == 0 then Trail.Rainbow(0.0) else Trail.Water(0.0)
      append(TrailSample(at, normal, jumps == 0), 0.0)
    else if !isAirborne then trail = Trail.Over
    else if distance > 1e-9 then
      trail = trail match
        case Trail.Over => Trail.Over
        case Trail.Water(since) => Trail.Water(leave(from, dx, dy, distance, normal, seconds, since, 4.0))
        case Trail.Rainbow(since) => Trail.Rainbow(leave(from, dx, dy, distance, normal, seconds, since, 2.0))

  /** Something every `spacing` points of this way, `since` of which are behind the whale already. Gives how many are, after it. */
  private def leave(from: Point, dx: Double, dy: Double, distance: Double, normal: Point, seconds: Double, since: Double,
                    spacing: Double): Double =
    var along = spacing - since
    while along <= distance + 1e-9 do
      val share = math.min(1.0, along / distance)
      append(TrailSample(Point(from.x + dx * share, from.y + dy * share), normal, jumps == 0), seconds * (1.0 - share))
      along += spacing
    val rest = (since + distance) % spacing
    if rest < 1e-9 || spacing - rest < 1e-9 then 0.0 else rest

  private def append(sample: TrailSample, age: Double): Unit =
    sample.age = age
    land(sample, 0.0)
    if !sample.isGone then
      if samples.length == JumpTrail.Capacity then samples.remove(0)
      samples += sample

  /** The drops that have come down on a ledge since the sample had the given age. */
  private def land(sample: TrailSample, before: Double): Unit =
    if !sample.isRainbow then
      val until = math.min(sample.age, 0.75)
      for lane <- 0 until 3 if !sample.landed(lane) do
        val x = sample.dropX(lane)
        val bottom = sample.dropY(lane) - 1.5
        val from = bottom - 20.0 * before - 90.0 * before * before
        val to = bottom - 20.0 * until - 90.0 * until * until
        for ledge <- ledges.find(ledge => x >= ledge.left && x < ledge.right && from >= ledge.y - 1e-9 && to <= ledge.y + 1e-9) do
          sample.landed(lane) = true
          val hit = math.max(before, (-20.0 + math.sqrt(math.max(0.0, 400.0 + 360.0 * (bottom - ledge.y)))) / 180.0)
          spill(x, ledge, math.max(0.0, sample.age - hit))

  /** Into a puddle that is there already, or a new one. */
  private def spill(x: Double, ledge: Ledge, age: Double): Unit =
    if age < 4.0 then
      puddles.find(puddle => math.abs(puddle.x - x) <= 6.0 && puddle.ledge == ledge) match
        case Some(puddle) =>
          puddle.width = math.min(12.0, puddle.width + 2.0)
          puddle.age = math.min(puddle.age, age)
        case None =>
          if puddles.length == JumpTrail.Capacity then puddles.remove(0)
          puddles += Puddle(x, ledge, age)

  // ---- drawing: solid squares in the space of the level's map, whose transform is given ----

  def draw(list: DrawList, transform: Transform): Unit =
    puddles.foreach(puddle => drawPuddle(list, transform, puddle))
    for sample <- samples do
      if sample.isRainbow then drawRainbow(list, transform, sample) else drawDrops(list, transform, sample)

  private def drawPuddle(list: DrawList, transform: Transform, puddle: Puddle): Unit =
    val fraction = puddle.age / 4.0
    val spread = 0.75 + 0.25 * math.min(puddle.age / 0.15, 1.0)
    val wanted = math.max(2.0, math.floor(puddle.width * spread * (1.0 - 0.6 * fraction) + 0.5))
    val wantedLeft = math.floor(puddle.x - wanted / 2.0 + 0.5)
    val left = math.max(puddle.ledge.left, wantedLeft)
    val right = math.min(puddle.ledge.right, wantedLeft + wanted)
    val width = right - left
    if width >= 1.0 then
      val x = (left + right) / 2.0
      val height = if puddle.age < 2.0 then 2.0 else 1.0
      square(list, transform, x, puddle.ledge.y + height / 2.0, width, height, JumpTrail.Water, 0.6 * (1.0 - fraction))
      square(list, transform, x, puddle.ledge.y + height - 0.5, math.max(1.0, math.floor(width * 0.5 + 0.5)), 1.0,
        JumpTrail.Glint, 0.45 * (1.0 - fraction))

  private def drawRainbow(list: DrawList, transform: Transform, sample: TrailSample): Unit =
    val alpha = 0.8 * math.max(0.0, 1.0 - sample.age / sample.lifetime)
    val spread = 32.0 - 6.0 * (math.abs(sample.normal.x) + math.abs(sample.normal.y))
    for (color, band) <- JumpTrail.Rainbow.zipWithIndex do
      val offset = (band.toDouble / 5.0 - 0.5) * spread
      square(list, transform, math.floor(sample.at.x + sample.normal.x * offset + 0.5),
        math.floor(sample.at.y + sample.normal.y * offset + 0.5), 6.0, 6.0, color, alpha)

  private def drawDrops(list: DrawList, transform: Transform, sample: TrailSample): Unit =
    val alpha = 0.8 * math.max(0.0, 1.0 - sample.age / sample.lifetime)
    for lane <- 0 until 3 if !sample.landed(lane) do
      val x = sample.dropX(lane)
      val y = math.floor(sample.dropY(lane) - 20.0 * sample.age - 90.0 * sample.age * sample.age + 0.5)
      square(list, transform, x, y, 2.0, 3.0, JumpTrail.Water, alpha)
      square(list, transform, x - 0.5, y + 0.5, 1.0, 1.0, Color.White, alpha)

  private def square(list: DrawList, transform: Transform, x: Double, y: Double, width: Double, height: Double,
                     color: Color, alpha: Double): Unit =
    list += Draw.Fill(Patch((x - width / 2.0).toFloat, (y - height / 2.0).toFloat, width.toFloat, height.toFloat, transform, color,
      math.floor(math.max(0.0, math.min(1.0, alpha)) * 255.0 + 0.5).toInt, None, list.group))

private object JumpTrail:
  private val Capacity = 48
  private val Water = Color(0, 114, 206)
  private val Glint = Color(150, 220, 255)
  private val Rainbow = Vector(Color(239, 82, 82), Color(255, 165, 66), Color(255, 221, 87), Color(86, 200, 116), Water, Color(150, 100, 225))
