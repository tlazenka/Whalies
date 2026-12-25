package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** A rectangle on screen. It is given in the node's own space, and `transform` takes that to the screen, whose origin is at the
  * bottom left. The colour and alpha multiply every texel.
  */
final case class Patch(x: Float, y: Float, width: Float, height: Float, transform: Transform, color: Color, alpha: Int,
                       role: Option[Role], group: Int)

/** One thing on screen. */
enum Draw:
  /** Part of an image, `source`, in its pixels from the top left. One that `isAdded` is not laid over the picture:
    * texel * colour * (texel's alpha * alpha) squared is added to it.
    */
  case Image(patch: Patch, texture: Int, source: Rect, flipX: Boolean, flipY: Boolean, isAdded: Boolean)
  /** One colour. */
  case Fill(patch: Patch)
  /** A map's layer of tiles, painted with its tile set. */
  case Tiles(patch: Patch, layer: TileLayer, texture: Int)
  /** A whole scene, of which only some tiles still show. */
  case Cut(grid: Grid, scene: Vector[Draw], group: Int)

/** A frame, back to front, or a part of one. What is added belongs to the scene with the number `group`. */
final class DrawList(val group: Int = 0, drawn: ArrayBuffer[Draw] = ArrayBuffer()):
  def +=(draw: Draw): Unit = drawn += draw
  def items: Vector[Draw] = drawn.toVector
  /** The same list, for things of another scene. */
  def of(scene: Int): DrawList = DrawList(scene, drawn)
