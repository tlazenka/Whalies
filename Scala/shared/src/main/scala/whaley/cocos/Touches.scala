package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** UITouch: a finger, from when it comes down until it is lifted, and where it was last seen, in points of the view from the top
  * left. Whoever keeps one can go on asking.
  */
final class Touch(var location: Point)

/** CCTouchDispatcher for one finger. The layer that came last is asked first, and a layer that claims a touch keeps it to
  * itself.
  */
final class TouchDispatcher:
  /** Whether there is a touch, and the layer that has claimed it. */
  private enum Tracking:
    case NoTouch
    case Following(touch: Touch, claimant: Option[Layer])

  private var tracking: Tracking = Tracking.NoTouch
  /** The layers that would be asked, in order. */
  private val layers: ArrayBuffer[Layer] = ArrayBuffer()
  /** Layers that come and go while a touch is being handed round do so afterwards. */
  private var isHandingRound = false
  private val coming: ArrayBuffer[Layer] = ArrayBuffer()
  private val going: ArrayBuffer[Layer] = ArrayBuffer()

  /** Off while one scene replaces another. */
  var isEnabled: Boolean = true

  def asked: Vector[Layer] = layers.toVector

  /** -addTargetedDelegate:priority:swallowsTouches: */
  def add(layer: Layer): Unit =
    if !isHandingRound then layers.prepend(layer)
    else if going.contains(layer) then going -= layer
    else coming += layer

  /** -removeDelegate: */
  def remove(layer: Layer): Unit =
    if !isHandingRound then drop(layer)
    else if coming.contains(layer) then coming -= layer
    else going += layer

  /** Whoever goes hears no more of the touch, not even after coming back. */
  private def drop(layer: Layer): Unit =
    layers -= layer
    tracking match
      case Tracking.Following(touch, Some(claimant)) if claimant eq layer => tracking = Tracking.Following(touch, None)
      case _ => ()

  private def handRound(tell: => Unit): Unit =
    isHandingRound = true
    tell
    isHandingRound = false
    coming.foreach(layer => layers.prepend(layer))
    coming.clear()
    going.foreach(layer => drop(layer))
    going.clear()

  private[cocos] def began(at: Point): Unit = tracking match
    case Tracking.Following(_, _) => () // one finger only
    case Tracking.NoTouch =>
      val touch = Touch(at)
      tracking = Tracking.Following(touch, None)
      if isEnabled then handRound:
        tracking = Tracking.Following(touch, layers.find(layer => layer.touchBegan(touch)))

  private[cocos] def moved(at: Point): Unit = tracking match
    case Tracking.NoTouch => ()
    case Tracking.Following(touch, claimant) =>
      touch.location = at
      if isEnabled then handRound(claimant.foreach(layer => layer.touchMoved(touch)))

  private[cocos] def ended(): Unit = lift(tellsClaimant = true)

  /** The system takes the touch away, of which no layer of the game wants to know. */
  private[cocos] def cancelled(): Unit = lift(tellsClaimant = false)

  private def lift(tellsClaimant: Boolean): Unit = tracking match
    case Tracking.NoTouch => ()
    case Tracking.Following(touch, claimant) =>
      if isEnabled && tellsClaimant then handRound(claimant.foreach(layer => layer.touchEnded(touch)))
      tracking = Tracking.NoTouch
