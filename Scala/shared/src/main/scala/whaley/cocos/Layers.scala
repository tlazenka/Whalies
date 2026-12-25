package whaley.cocos

/** CCScene: what the director runs. The game's menu is one that takes touches itself. */
class Scene(director: Director) extends Layer(director):
  /** The scene will not be shown again. In the original, this is when it is freed. */
  def gone(): Unit = ()

  /** It will never be shown at all, or not again. */
  private[cocos] def forget(): Unit =
    cleanup()
    gone()

/** CCLayer: as large as the screen, and touchable when it says so. */
class Layer(director: Director) extends Node(director):
  private var takesTouches = false

  anchor = Point(0.5, 0.5)
  size = director.winSize
  isPlacedByCorner = true

  def isTouchEnabled: Boolean = takesTouches
  def isTouchEnabled_=(enabled: Boolean): Unit =
    if takesTouches != enabled then
      takesTouches = enabled
      if isRunning then
        if enabled then director.touches.add(this) else director.touches.remove(this)

  /** Where a touch is on this layer. */
  protected def placeOf(touch: Touch): Point = convertToNodeSpace(director.convertToGL(touch.location))

  /** Whether the layer claims the touch, and with it what becomes of it. */
  def touchBegan(touch: Touch): Boolean = true
  def touchMoved(touch: Touch): Unit = ()
  def touchEnded(touch: Touch): Unit = ()

  override def onEnter(): Unit =
    if takesTouches then director.touches.add(this)
    super.onEnter()

  override def onExit(): Unit =
    if takesTouches then director.touches.remove(this)
    super.onExit()

/** CCLayerColor */
class LayerColor(director: Director, shade: Color, alpha: Int, area: Size) extends Layer(director):
  color = shade
  opacity = alpha
  size = area

  override protected[whaley] def draw(list: DrawList, transform: Transform): Unit =
    list += Draw.Fill(patch(0.0f, 0.0f, size.width.toFloat, size.height.toFloat, transform, list))
