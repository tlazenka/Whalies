package whaley.cocos

/** CCAction: what a node is to do over time. This is only the plan. A node that begins it gets a task that carries it out. */
enum Action:
  /** A change that takes its time. */
  case Over(seconds: Double, change: Change)
  /** Happens at once. */
  case Call(what: () => Unit)
  /** CCSequence, of two. Longer ones nest to the left. */
  case Sequence(first: Action, second: Action)
  /** CCRepeatForever */
  case Forever(action: Action)

  infix def andThen(next: Action): Action = Sequence(this, next)
  def forever: Action = Forever(this)

  /** cocos2d gives a change that is to take no time the least there is. */
  def duration: Double = this match
    case Over(seconds, _) => Action.atLeast(seconds)
    case Sequence(first, second) => Action.atLeast(first.duration + second.duration)
    case Call(_) | Forever(_) => 0.0

  private[cocos] def isInstant: Boolean = this match
    case Call(_) => true
    case _ => false

  private[cocos] def on(node: Node): Task = this match
    case Forever(action) => Laps(action, node)
    case _ => Once(this, node)

  /** Begins on a node. What comes back takes the action to a point between its beginning, 0, and its end, 1. */
  private[cocos] def begin(node: Node): Double => Unit = this match
    case Over(seconds, change) => change.begin(node, seconds)
    case Call(what) => _ => what()
    case Sequence(first, second) =>
      val both = InTurn(first, second, first.duration / duration, node)
      progress => both.update(progress)
    case Forever(_) => throw IllegalStateException("An action that goes on for ever cannot be a part of another")

object Action:
  private def atLeast(seconds: Double): Double = if seconds == 0.0 then 1.1920928955078125e-07 else seconds

/** What an action changes about its node: CCActionInterval's subclasses. */
enum Change:
  case Wait
  case RotateBy(degrees: Float)
  case MoveTo(destination: Point)
  case ScaleTo(scale: Float)
  case FadeTo(opacity: Int)
  case FadeIn, FadeOut
  /** CCAnimate: the frames one after the other, all for equally long. */
  case Animate(frames: Vector[SpriteFrame])
  /** CCTurnOffTiles: the node goes, tile by tile, in a shuffled order. */
  case TurnOffTiles(columns: Int, rows: Int)

  def over(seconds: Double): Action = Action.Over(seconds, this)

  /** Every kind remembers what the node was like when it began. Progress runs from 0 to 1. */
  private[cocos] def begin(node: Node, seconds: Double): Double => Unit = this match
    case Wait => _ => ()
    case RotateBy(degrees) =>
      val startX = node.rotationX
      val startY = node.rotationY
      progress =>
        node.rotationX = (startX + degrees * progress).toFloat
        node.rotationY = (startY + degrees * progress).toFloat
    case MoveTo(destination) =>
      // It adds to whatever else moves the node (CC_ENABLE_STACKABLE_ACTIONS).
      var origin = node.position
      var previous = origin
      val way = destination - origin
      progress =>
        val now = node.position
        origin = Point(origin.x + (now.x - previous.x), origin.y + (now.y - previous.y))
        previous = Point(origin.x + way.x * progress, origin.y + way.y * progress)
        node.position = previous
    case ScaleTo(scale) =>
      val startX = node.scaleX
      val startY = node.scaleY
      val changeX = scale - startX
      val changeY = scale - startY
      progress =>
        node.scaleX = (startX + changeX * progress).toFloat
        node.scaleY = (startY + changeY * progress).toFloat
    case FadeTo(opacity) =>
      val from = node.opacity
      progress => node.opacity = (from + (opacity - from) * progress).toInt
    case FadeIn => progress => node.opacity = (255 * progress).toInt
    case FadeOut => progress => node.opacity = (255 * (1.0 - progress)).toInt
    case Animate(frames) =>
      val whole = seconds.toFloat
      val one = whole / frames.length.toFloat
      val showsAt = Vector.tabulate(frames.length)(i => (i.toFloat * one) / whole)
      var next = 0
      progress =>
        // fmodf: in single precision, the last moment before the end may count as the beginning.
        val time = if progress < 1.0 then (progress.toFloat % 1.0f).toDouble else progress
        while next < frames.length && showsAt(next) <= time do
          node match
            case sprite: Sprite => sprite.show(frames(next))
            case _ => ()
          next += 1
    case TurnOffTiles(columns, rows) =>
      val order = Random.shuffled(columns * rows)
      node.grid = Some(Grid(columns, rows, order, 0))
      progress => node.grid = Some(Grid(columns, rows, order, (progress * (columns * rows).toFloat).toInt))

/** Which of two actions is on, and what takes it on. */
private enum Half:
  case Neither
  case First(update: Double => Unit)
  case Second(update: Double => Unit)

/** Two actions, one after the other: the first has the time until `split`. */
private final class InTurn(first: Action, second: Action, split: Double, node: Node):
  private var half: Half = Half.Neither

  def update(progress: Double): Unit =
    if progress < split then
      val inner = progress / split
      half match
        case Half.First(update) => update(inner)
        case _ =>
          val update = first.begin(node)
          update(inner)
          half = Half.First(update)
    else
      val inner = if split == 1.0 then 1.0 else (progress - split) / (1.0 - split)
      half match
        case Half.Second(update) => if !second.isInstant then update(inner)
        case before =>
          before match
            case Half.First(update) => update(1.0)
            case _ => first.begin(node)(1.0) // It was skipped, and happens all the same.
          val update = second.begin(node)
          update(inner)
          half = Half.Second(update)

/** An action's own clock. Its first tick only starts it. */
private enum Clock:
  case Ready
  case Running(elapsed: Double)

/** An action that a node has begun. */
private final class Once(action: Action, node: Node) extends Task:
  private val duration = action.duration
  private val update = action.begin(node)
  private var clock: Clock = Clock.Ready

  private def elapsed: Double = clock match
    case Clock.Ready => 0.0
    case Clock.Running(elapsed) => elapsed

  /** By how much it took too long: a frame rarely ends when an action does. */
  def overrun: Double = elapsed - duration
  override def isDone: Boolean = elapsed >= duration

  override def step(seconds: Double): Unit =
    clock = clock match
      case Clock.Ready => Clock.Running(0.0)
      case Clock.Running(elapsed) => Clock.Running(elapsed + seconds)
    update(math.max(0.0, math.min(1.0, elapsed / duration)))

/** Again and again. What a lap took too long is taken off the next one. */
private final class Laps(action: Action, node: Node) extends Task:
  private var lap = Once(action, node)

  override def isDone: Boolean = false

  override def step(seconds: Double): Unit =
    lap.step(seconds)
    if lap.isDone then
      val rest = lap.overrun
      lap = Once(action, node)
      lap.step(0.0)
      lap.step(rest)
