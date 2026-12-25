package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** Whether a node is on stage, and whether time passes for it. Only then do its actions and timers go on. */
enum Presence:
  case Offstage, Onstage, Halted

/** What the game says a thing on screen is, for a look that shows it another way. */
trait Role

/** CCGrid3D under CCTurnOffTiles: a scene is cut into tiles of the screen, of which the first `gone` in this order do not show
  * any more. Tile (column, row) has the number column * rows + row, and row 0 is at the bottom.
  */
final case class Grid(columns: Int, rows: Int, order: Vector[Int], gone: Int):
  /** Which tiles do, by their numbers. */
  def shown: Vector[Boolean] =
    val out = order.take(gone).toSet
    Vector.tabulate(order.length)(tile => !out.contains(tile))

/** CCNode: a place in the tree of things on screen. Rotation and scale are single precision and so is the arithmetic
  * around them, as in cocos2d, whose results this has to give to the last bit.
  */
class Node(val director: Director):
  var position: Point = Point.Zero
  var rotationX: Float = 0.0f
  var rotationY: Float = 0.0f
  var scaleX: Float = 1.0f
  var scaleY: Float = 1.0f
  var isVisible: Boolean = true
  /** From 0 to 1 across the node: this point of it is at its position. */
  var anchor: Point = Point.Zero
  /** The anchor is only what the node turns and grows around, and its bottom left corner is at its position. */
  var isPlacedByCorner: Boolean = false
  var size: Size = Size(0.0, 0.0)
  var zOrder: Int = 0
  var tag: Int = -1
  var parent: Option[Node] = None
  val children: ArrayBuffer[Node] = ArrayBuffer()
  /** The scene as it goes, tile by tile. */
  var grid: Option[Grid] = None

  private var presence = Presence.Offstage
  private var needsSorting = false
  /** It has been added, and not been drawn since. */
  private var isNew = false

  /** CCRGBAProtocol: only sprites, colour layers and labels show these. What shows is not what was set where a label's
    * letters take its colour and opacity.
    */
  private var ownOpacity = 255
  private var ownColor = Color.White
  var shownOpacity: Int = 255
  var shownColor: Color = Color.White
  protected var isPassingColorOn: Boolean = false

  /** For the draw list: what the game says this is, and, on a scene, the number of the scene. */
  var role: Option[Role] = None
  var group: Int = 0

  // ---- geometry ----

  def scaledWidth: Double = size.width * scaleX
  def scaledHeight: Double = size.height * scaleY

  def scale_=(scale: Float): Unit =
    scaleX = scale
    scaleY = scale
  def scale: Float = scaleX

  def rotation_=(degrees: Float): Unit =
    rotationX = degrees
    rotationY = degrees
  def rotation: Float = rotationX

  /** -nodeToParentTransform */
  def nodeToParentTransform: Transform =
    val anchorX = size.width * anchor.x
    val anchorY = size.height * anchor.y
    var x = position.x.toFloat
    var y = position.y.toFloat
    if isPlacedByCorner then
      x = (x + anchorX).toFloat
      y = (y + anchorY).toFloat
    var cx = 1.0f
    var sx = 0.0f
    var cy = 1.0f
    var sy = 0.0f
    if rotationX != 0.0f || rotationY != 0.0f then
      val radiansX = -(rotationX * 0.01745329252f)
      val radiansY = -(rotationY * 0.01745329252f)
      cx = Trig.cos(radiansX)
      sx = Trig.sin(radiansX)
      cy = Trig.cos(radiansY)
      sy = Trig.sin(radiansY)
    if !(anchorX == 0.0 && anchorY == 0.0) then
      x = (x + (cy * -anchorX * scaleX + -sx * -anchorY * scaleY)).toFloat
      y = (y + (sy * -anchorX * scaleX + cx * -anchorY * scaleY)).toFloat
    Transform((cy * scaleX).toDouble, (sy * scaleX).toDouble, (-sx * scaleY).toDouble, (cx * scaleY).toDouble, x.toDouble, y.toDouble)

  private def nodeToWorldTransform: Transform =
    var t = nodeToParentTransform
    var above = parent
    while above.nonEmpty do
      t = t.concat(above.get.nodeToParentTransform)
      above = above.get.parent
    t

  def convertToNodeSpace(world: Point): Point = nodeToWorldTransform.inverted.applyTo(world)
  def convertToWorldSpace(point: Point): Point = nodeToWorldTransform.applyTo(point)

  // ---- colour ----

  def opacity: Int = ownOpacity
  def opacity_=(value: Int): Unit =
    ownOpacity = value
    shownOpacity = value
    if isPassingColorOn then passOpacityOn(255)

  def color: Color = ownColor
  def color_=(value: Color): Unit =
    ownColor = value
    shownColor = value
    if isPassingColorOn then passColorOn(Color.White)

  private[cocos] def passOpacityOn(parentOpacity: Int): Unit =
    shownOpacity = (ownOpacity * parentOpacity / 255.0).toInt
    if isPassingColorOn then children.foreach(child => child.passOpacityOn(shownOpacity))

  private[cocos] def passColorOn(parentColor: Color): Unit =
    shownColor = Color((ownColor.red * parentColor.red / 255.0).toInt,
      (ownColor.green * parentColor.green / 255.0).toInt, (ownColor.blue * parentColor.blue / 255.0).toInt)
    if isPassingColorOn then children.foreach(child => child.passColorOn(shownColor))

  // ---- the tree ----

  /** -addChild:z:tag: */
  def add(child: Node, z: Int = 0): Unit =
    needsSorting = true
    children += child
    child.zOrder = z
    child.isNew = true
    child.parent = Some(this)
    if isRunning then child.onEnter()

  /** -removeChild:cleanup: */
  def remove(child: Node, isCleanedUp: Boolean = true): Unit =
    if children.contains(child) then
      if isRunning then child.onExit()
      if isCleanedUp then child.cleanup()
      child.parent = None
      children -= child

  def childByTag(wanted: Int): Option[Node] = children.find(child => child.tag == wanted)

  /** -sortAllChildren: by z order, and then as they came. But cocos2d forgets when that was once it has drawn a child, so one that
    * was never visible goes behind its equals.
    */
  protected def sortChildren(): Unit =
    if needsSorting then children.sortInPlaceBy(child => (child.zOrder, child.isNew))
    needsSorting = false

  // ---- on stage and off ----

  /** While its children are told something, others may come. They are told as well, as in cocos2d. */
  private def eachChild(tell: Node => Unit): Unit =
    var i = 0
    while i < children.length do
      tell(children(i))
      i += 1

  def isRunning: Boolean = presence != Presence.Offstage

  def onEnter(): Unit =
    eachChild(child => child.onEnter())
    presence = Presence.Onstage

  def onExit(): Unit =
    presence = Presence.Offstage
    eachChild(child => child.onExit())

  /** -pauseSchedulerAndActions, and the other way round. A node that is not on stage stands still anyway. */
  def halt(): Unit = if isRunning then presence = Presence.Halted
  def resume(): Unit = if isRunning then presence = Presence.Onstage

  // ---- time ----

  private[cocos] def isMoving: Boolean = presence == Presence.Onstage

  def run(action: Action): Unit = director.scheduler.actions.add(this, action.on(this))

  /** Calls `act` with the seconds since it last did, whenever `interval` of them have passed; 0 is every frame. */
  def every(interval: Double)(act: Double => Unit): Timer =
    val timer = Timer(interval, act)
    director.scheduler.timers.add(this, timer)
    timer
  def stop(timer: Timer): Unit = director.scheduler.timers.remove(this, timer)

  def cleanup(): Unit =
    director.scheduler.forget(this)
    eachChild(child => child.cleanup())

  // ---- drawing ----

  /** -visit. More than drawing: it is where cocos2d sorts the children. */
  def visit(list: DrawList, parentTransform: Transform): Unit =
    if isVisible then
      val transform = nodeToParentTransform.concat(parentTransform)
      val own = if group != 0 then list.of(group) else list
      grid match
        case None => visitContents(own, transform)
        case Some(cut) =>
          val scene = DrawList(own.group)
          visitContents(scene, transform)
          own += Draw.Cut(cut, scene.items, own.group)
      isNew = false

  protected def visitContents(list: DrawList, transform: Transform): Unit =
    sortChildren()
    for child <- children if child.zOrder < 0 do child.visit(list, transform)
    draw(list, transform)
    for child <- children if child.zOrder >= 0 do child.visit(list, transform)

  protected[whaley] def draw(list: DrawList, transform: Transform): Unit = ()

  /** A rectangle in this node's colours. */
  protected def patch(x: Float, y: Float, width: Float, height: Float, transform: Transform, list: DrawList): Patch =
    Patch(x, y, width, height, transform, shownColor, shownOpacity, role, list.group)
