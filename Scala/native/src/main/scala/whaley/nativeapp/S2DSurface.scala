package whaley.nativeapp

import java.io.File
import s2d.core.Drawing
import s2d.textures.{Images, Textures}
import s2d.types.{BlendMode, Color as Paint, Image, PixelFormat, Rectangle, RenderTexture2D, Texture2D, TextureFilter, TextureWrap, Vector2}
import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*
import whaley.core.*

/** Paints the game with S2D into a texture of its own size, a pixel for a point, as the original did on its phone. As
  * there, colours are multiplied by their alpha before anything is smoothed or laid over something else.
  */
private final class S2DSurface(width: Int, height: Int, directory: File) extends Surface:
  private val White = Paint(255, 255, 255)
  /** One white pixel, for plain colours. */
  private val plain = upload(Images.create(1, 1, White), "a plain colour", isUnsmoothed = false)
  /** Those of Look.images. */
  private val textures: Vector[Option[Texture2D]] = Look.images.indices.toVector.map(index => load(index))
  private val picture = makeTarget()
  /** What is painted into just now: the picture, or a scene of which only some parts will show. */
  private var target = picture
  /** Textures for such scenes. There is another scene in one of them if a change of scenes has overtaken the one before. */
  private val spares: ArrayBuffer[RenderTexture2D] = ArrayBuffer()

  private def makeTarget(): RenderTexture2D =
    Textures.loadRenderTexture(width, height).getOrElse(throw IllegalStateException("S2D could not make a texture to paint into"))

  private def load(index: Int): Option[Texture2D] =
    if Look.isShown(index) then
      val path = File(directory, Look.images(index)).getAbsolutePath
      Some(upload(Images.load(path), path, Look.isUnsmoothed(index)))
    else None

  private def upload(loaded: Option[Image], name: String, isUnsmoothed: Boolean): Texture2D =
    val image = loaded.getOrElse(throw IllegalStateException(s"S2D could not read $name"))
    multiplyByAlpha(image)
    val uploaded = Textures.loadFromImage(image)
    Images.unload(image)
    val texture = uploaded.getOrElse(throw IllegalStateException(s"S2D could not upload $name"))
    Textures.setFilter(texture, if isUnsmoothed then TextureFilter.Point else TextureFilter.Bilinear)
    Textures.setWrap(texture, TextureWrap.Clamp)
    texture

  private def multiplyByAlpha(image: Image): Unit =
    if image.format == PixelFormat.UncompressedR8G8B8A8.value then
      // Millions of them, so this is a plain loop.
      var i = 0
      while i < image.width * image.height * 4 do
        val alpha = image.data(i + 3) & 255
        image.data(i) = ((image.data(i) & 255) * alpha / 255).toByte
        image.data(i + 1) = ((image.data(i + 1) & 255) * alpha / 255).toByte
        image.data(i + 2) = ((image.data(i + 2) & 255) * alpha / 255).toByte
        i += 4

  def close(): Unit =
    textures.foreach(loaded => loaded.foreach(texture => Textures.unload(texture)))
    Textures.unload(plain)
    Textures.unloadRenderTexture(picture)
    spares.foreach(spare => Textures.unloadRenderTexture(spare))

  // ---- frames ----

  def paint(list: DrawList, painter: Painter): Unit =
    Drawing.beginTexture(picture)
    Drawing.clear(Paint(0, 0, 0))
    Drawing.beginBlend(BlendMode.AlphaPremultiply)
    painter.paint(list, this)
    Drawing.endBlend()
    Drawing.endTexture()

  /** The picture, on the window. */
  def show(view: Viewport): Unit =
    val right = view.left + view.game.width * view.scale
    val bottom = view.top + view.game.height * view.scale
    painted(picture, Area(0, 0, width, height), Vector2(view.left.toFloat, view.top.toFloat), Vector2(right.toFloat, bottom.toFloat))

  /** A part of what was painted into a texture. Its rows count from the bottom, so top and bottom change places. */
  private def painted(from: RenderTexture2D, part: Area, topLeft: Vector2, bottomRight: Vector2): Unit =
    Textures.drawQuad(from.texture, Rectangle(part.x.toFloat, (height - part.y - part.height).toFloat, part.width.toFloat, part.height.toFloat),
      Vector2(topLeft.x, bottomRight.y), bottomRight, Vector2(bottomRight.x, topLeft.y), topLeft, White)

  // ---- what a frame is made of ----

  private def paintOf(patch: Patch): Paint =
    val color = patch.color
    val alpha = patch.alpha
    Paint(color.red * alpha / 255, color.green * alpha / 255, color.blue * alpha / 255, alpha)

  private def quad(texture: Texture2D, source: Rect, w: Double, h: Double, place: Transform, paint: Paint): Unit =
    def corner(x: Double, y: Double): Vector2 =
      val at = place.applyTo(Point(x, y))
      Vector2(at.x.toFloat, at.y.toFloat)
    val part = Rectangle(source.x.toFloat, source.y.toFloat, source.width.toFloat, source.height.toFloat)
    Textures.drawQuad(texture, part, corner(0.0, 0.0), corner(w, 0.0), corner(w, h), corner(0.0, h), paint)

  override def image(draw: Draw.Image, place: Transform): Unit =
    val patch = draw.patch
    if draw.isAdded then Drawing.beginBlend(BlendMode.Additive)
    for texture <- textures(draw.texture) do quad(texture, draw.source, patch.width.toDouble, patch.height.toDouble, place, paintOf(patch))
    if draw.isAdded then Drawing.beginBlend(BlendMode.AlphaPremultiply)

  override def fill(draw: Draw.Fill, place: Transform): Unit =
    val patch = draw.patch
    quad(plain, Rect(0.0, 0.0, 1.0, 1.0), patch.width.toDouble, patch.height.toDouble, place, paintOf(patch))

  /** One quad for each tile on the picture. A map is neither turned nor scaled. */
  override def tiles(draw: Draw.Tiles, place: Transform): Unit =
    val layer = draw.layer
    val paint = paintOf(draw.patch)
    def left(column: Int): Double = place.tx + column * layer.tileWidth
    def top(row: Int): Double = place.ty + row * layer.tileHeight
    for
      texture <- textures(draw.texture)
      row <- 0 until layer.height if top(row) > -layer.tileHeight && top(row) < height
      column <- 0 until layer.width if left(column) > -layer.tileWidth && left(column) < width
      tile <- layer.sourceAt(column, row)
    do quad(texture, tile, tile.width, tile.height, Transform.Identity.copy(tx = left(column), ty = top(row)), paint)

  override def within(areas: Vector[Area])(paint: => Unit): Unit =
    val outer = target
    val scene = if spares.isEmpty then makeTarget() else spares.remove(spares.length - 1)
    paintInto(scene)
    Drawing.clear(Paint(0, 0, 0, 0))
    paint
    paintInto(outer)
    for area <- areas do
      painted(scene, area, Vector2(area.x.toFloat, area.y.toFloat), Vector2((area.x + area.width).toFloat, (area.y + area.height).toFloat))
    spares += scene

  private def paintInto(other: RenderTexture2D): Unit =
    Drawing.endTexture()
    Drawing.beginTexture(other)
    target = other
