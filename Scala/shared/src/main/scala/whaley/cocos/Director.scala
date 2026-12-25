package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** Whether time passes. A paused game still draws, but only on every 15th refresh of the display. */
enum Pace(val refreshes: Int):
  case Playing extends Pace(1)
  case Paused extends Pace(15)

/** CCDirectorIOS with its display link: runs the scenes, one frame at a time, on a display that refreshes 60 times a
  * second. What a frame shows is in `draws`.
  */
final class Director(val winSize: Size):
  val random: Random = Random()
  val scheduler: Scheduler = Scheduler()
  val touches: TouchDispatcher = TouchDispatcher()
  private val projection = Projection(winSize)

  /** The scene on show, which may be a change from one to another, and the one that takes its place at the end of the frame. */
  private var running: Option[Scene] = None
  private var next: Option[Scene] = None
  /** Scenes that were to come, and now do not. */
  private val dropped: ArrayBuffer[Scene] = ArrayBuffer()

  private var pace = Pace.Playing
  /** The display link: so many refreshes until the next frame, or none in the background. */
  private var link: Option[Int] = None
  /** The clock at the last frame. Without it, the next frame passes no time. */
  private var lastTimestamp: Option[Double] = None
  private var frameTime = 0.0
  private var frames = 0
  private var drawn = DrawList()

  def scene: Scene = running.get
  def draws: DrawList = drawn
  def isPaused: Boolean = pace == Pace.Paused
  /** The seconds the last frame was given. */
  def lastFrameTime: Double = frameTime
  /** How many frames have been drawn. */
  def frameCount: Int = frames

  // ---- scenes ----

  /** -runWithScene: draws its first frame at once. */
  def runWithScene(scene: Scene): Unit =
    next = Some(scene)
    drawScene()
    startAnimation()

  /** -replaceScene: at the end of this frame. */
  def replaceScene(scene: Scene): Unit =
    next match
      case Some(change: SceneChange) => dropped += change.incoming
      case _ => ()
    next = Some(scene)

  private def show(scene: Scene): Unit =
    val before = running
    running = Some(scene)
    next = None
    (before, scene) match
      // A change that is asked for during another gets to be drawn on top of that one, and that is all: it never begins.
      case (Some(_: SceneChange), _: SceneChange) => ()
      case (Some(change: SceneChange), _) => change.end()
      case _ => scene.onEnter()

  /** At the end of every touch and every refresh, when the original frees what nobody holds any more. */
  private def sweep(): Unit =
    dropped.foreach(scene => scene.forget())
    dropped.clear()

  // ---- time ----

  /** -pause: nothing moves. */
  def pause(): Unit = if pace != Pace.Paused then turnTo(Pace.Paused)

  def resume(): Unit =
    if pace != Pace.Playing then
      turnTo(Pace.Playing)
      frameTime = 0.0

  /** A new display link fires on the next refresh. */
  private def turnTo(other: Pace): Unit =
    pace = other
    if link.nonEmpty then
      stopAnimation()
      startAnimation()

  /** The next frame passes no time, as after the clock was set. */
  def skipTime(): Unit = lastTimestamp = None

  def startAnimation(): Unit =
    skipTime()
    if link.isEmpty then link = Some(0)

  def stopAnimation(): Unit = link = None

  /** The display refreshes; `timestamp` is its clock, in seconds. Whether a new frame was drawn. */
  def refresh(timestamp: Double): Boolean = link match
    case None => false
    case Some(0) =>
      link = Some(pace.refreshes - 1)
      frameTime = lastTimestamp.fold(0.0)(last => math.max(0.0, timestamp - last))
      lastTimestamp = Some(timestamp)
      drawScene()
      sweep()
      true
    case Some(refreshes) =>
      link = Some(refreshes - 1)
      false

  private def drawScene(): Unit =
    if pace == Pace.Playing then scheduler.step(frameTime)
    next.foreach(scene => show(scene))
    drawn = DrawList()
    scene.visit(drawn, Transform.Identity)
    frames += 1

  // ---- touches: one finger, in points of the view from the top left ----

  def touchBegan(at: Point): Unit =
    touches.began(at)
    sweep()
  def touchMoved(at: Point): Unit =
    touches.moved(at)
    sweep()
  def touchEnded(): Unit =
    touches.ended()
    sweep()
  def touchCancelled(): Unit = touches.cancelled()

  /** A point of the view in the coordinates of the scenes. */
  def convertToGL(point: Point): Point = projection.toGL(point)

/** CCTransitionTurnOffTiles: the old scene goes tile by tile, and the new one is underneath. */
final class SceneChange(director: Director, seconds: Double, val incoming: Scene) extends Scene(director):
  /** What was on show when the change was made. That may be another change, which is still under way. */
  val outgoing: Scene = director.scene

  override def onEnter(): Unit =
    super.onEnter()
    director.touches.isEnabled = false
    incoming.onEnter()
    val aspect = (director.winSize.width / director.winSize.height).toFloat
    outgoing.run(Change.TurnOffTiles((12 * aspect).toInt, 12).over(seconds)
      andThen Action.Call(() => handOver())
      andThen Action.Call(() => outgoing.grid = None))

  /** All tiles are gone. The new scene takes over in the next frame. */
  private def handOver(): Unit =
    outgoing.isVisible = false
    every(0.0): _ =>
      director.replaceScene(incoming)
      outgoing.isVisible = true

  override def onExit(): Unit =
    super.onExit()
    director.touches.isEnabled = true
    outgoing.onExit()

  override def cleanup(): Unit =
    super.cleanup()
    outgoing.cleanup()

  /** The new scene has taken over. */
  private[cocos] def end(): Unit =
    onExit()
    cleanup()
    outgoing match
      // This change was asked for while the one below it was under way, so it is that one's new scene that has taken over. The
      // original loses track here: the scene that has gone is never freed.
      case _: SceneChange => incoming.forget()
      case scene => scene.gone()

  override protected def visitContents(list: DrawList, transform: Transform): Unit =
    incoming.visit(list, transform)
    outgoing.visit(list, transform)

/** The projection cocos2d sets up, and -convertToGL:, which inverts it in single precision with kazmath's elimination:
  * the answer is not simply (x, height - y), and the game goes by it. Element (row, column) of a matrix is at row + 4 * column.
  */
private[cocos] final class Projection(size: Size):
  /** kmMat4OrthographicProjection(0, width, 0, height, -1024, 1024) */
  private val matrix: Array[Float] =
    val right = size.width.toFloat
    val top = size.height.toFloat
    val m = new Array[Float](16)
    m(0) = 2.0f / right
    m(5) = 2.0f / top
    m(10) = -2.0f / 2048.0f
    m(12) = -(right / right)
    m(13) = -(top / top)
    m(15) = 1.0f
    m

  private val z = matrix(14) / matrix(15)
  private val inverse = Projection.inverted(matrix)

  def toGL(point: Point): Point =
    val x = (2.0 * point.x / size.width - 1.0).toFloat
    val y = (1.0 - 2.0 * point.y / size.height).toFloat
    def row(i: Int): Float = x * inverse(i) + y * inverse(4 + i) + z * inverse(8 + i) + 1.0f * inverse(12 + i)
    Point((row(0) / row(3)).toDouble, (row(1) / row(3)).toDouble)

private object Projection:
  private def swap(m: Array[Float], i: Int, j: Int): Unit =
    val kept = m(i)
    m(i) = m(j)
    m(j) = kept

  /** gaussj(), which compares the pivots as whole numbers. */
  private def inverted(matrix: Array[Float]): Array[Float] =
    val m = new Array[Float](16)
    for i <- 0 until 16 do m(i) = matrix(i)
    val pivots = ArrayBuffer[(Int, Int)]()
    val used = new Array[Boolean](4)
    for _ <- 0 until 4 do
      var largest = 0.0f
      var row = 0
      var column = 0
      for j <- 0 until 4 if !used(j); k <- 0 until 4 if !used(k) do
        val candidate = math.abs(m(j + 4 * k).toInt).toFloat
        if candidate >= largest then
          largest = candidate
          row = j
          column = k
      used(column) = true
      if row != column then for l <- 0 until 4 do swap(m, row + 4 * l, column + 4 * l)
      pivots += ((row, column))
      val scale = 1.0f / m(column + 4 * column)
      m(column + 4 * column) = 1.0f
      for l <- 0 until 4 do m(column + 4 * l) = m(column + 4 * l) * scale
      for other <- 0 until 4 if other != column do
        val factor = m(other + 4 * column)
        m(other + 4 * column) = 0.0f
        for l <- 0 until 4 do m(other + 4 * l) = m(other + 4 * l) - m(column + 4 * l) * factor
    for (row, column) <- pivots.reverse if row != column; k <- 0 until 4 do swap(m, k + 4 * row, k + 4 * column)
    m
