package whaley.web

import org.scalajs.dom
import org.scalajs.dom.html
import scala.collection.mutable.HashMap
import whaley.cocos.*
import whaley.core.*

/** Paints the game's picture on a canvas of the picture's size. `images` are those of Look.images. */
private final class CanvasSurface(picture: html.Canvas, images: Vector[html.Image]) extends Surface:
  private val pen = Canvases.pen(picture)
  /** Images in another colour, by the image, the colour and whether they are to be added; and whole maps, by their place and their
    * tiles.
    */
  private val coloured: HashMap[(Int, Color, Boolean), html.Canvas] = HashMap()
  private val maps: HashMap[(Int, Int), html.Canvas] = HashMap()

  /** A new frame, black before anything is painted. */
  def clear(): Unit =
    pen.setTransform(1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
    pen.globalAlpha = 1.0
    pen.globalCompositeOperation = "source-over"
    pen.fillStyle = "#000000"
    pen.fillRect(0.0, 0.0, picture.width.toDouble, picture.height.toDouble)

  private def set(patch: Patch, place: Transform, isAdded: Boolean = false): Unit =
    val alpha = patch.alpha / 255.0
    pen.setTransform(place.a, place.b, place.c, place.d, place.tx, place.ty)
    // What is added is weighted by its alpha twice, see Draw.Image; `inColor` has done so for the image's.
    pen.globalAlpha = if isAdded then alpha * alpha else alpha
    pen.globalCompositeOperation = if isAdded then "lighter" else "source-over"

  override def image(draw: Draw.Image, place: Transform): Unit =
    val patch = draw.patch
    val source = draw.source
    val width = patch.width.toDouble
    val height = patch.height.toDouble
    set(patch, place, draw.isAdded)
    pen.imageSmoothingEnabled = !Look.isUnsmoothed(draw.texture)
    if patch.color == Color.White && !draw.isAdded then
      pen.drawImage(images(draw.texture), source.x, source.y, source.width, source.height, 0.0, 0.0, width, height)
    else pen.drawImage(inColor(draw), source.x, source.y, source.width, source.height, 0.0, 0.0, width, height)

  override def fill(draw: Draw.Fill, place: Transform): Unit =
    set(draw.patch, place)
    pen.fillStyle = Canvases.css(draw.patch.color)
    pen.fillRect(0.0, 0.0, draw.patch.width.toDouble, draw.patch.height.toDouble)

  /** The map is one image, so that no seams show between its tiles where they fall between pixels. */
  override def tiles(draw: Draw.Tiles, place: Transform): Unit =
    set(draw.patch, place)
    pen.imageSmoothingEnabled = false
    pen.drawImage(wholeMap(draw), 0.0, 0.0)

  override def within(areas: Vector[Area])(paint: => Unit): Unit =
    pen.save()
    pen.setTransform(1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
    pen.beginPath()
    for area <- areas do pen.rect(area.x.toDouble, area.y.toDouble, area.width.toDouble, area.height.toDouble)
    pen.clip()
    paint
    pen.restore()

  /** An image whose every pixel is multiplied by the draw's colour. There are few colours in the game. */
  private def inColor(draw: Draw.Image): html.Canvas =
    val color = draw.patch.color
    coloured.getOrElseUpdate((draw.texture, color, draw.isAdded), {
      val image = images(draw.texture)
      val made = Canvases.create(image.naturalWidth, image.naturalHeight)
      made.setAttribute("data-whaley-asset", Look.images(draw.texture))
      val brush = Canvases.pen(made)
      brush.drawImage(image, 0.0, 0.0)
      brush.globalCompositeOperation = "multiply"
      brush.fillStyle = Canvases.css(color)
      brush.fillRect(0.0, 0.0, made.width.toDouble, made.height.toDouble)
      // Where the image was see-through it still is, and more so if it is to be added.
      brush.globalCompositeOperation = "destination-in"
      brush.drawImage(image, 0.0, 0.0)
      if draw.isAdded then brush.drawImage(image, 0.0, 0.0)
      made
    })

  private def wholeMap(draw: Draw.Tiles): html.Canvas =
    val layer = draw.layer
    maps.getOrElseUpdate((layer.index, draw.texture), {
      val made = Canvases.create(layer.width * layer.tileWidth, layer.height * layer.tileHeight)
      made.setAttribute("data-whaley-asset", Look.images(draw.texture))
      made.setAttribute("data-whaley-map", layer.index.toString)
      val brush = Canvases.pen(made)
      for row <- 0 until layer.height; column <- 0 until layer.width; tile <- layer.sourceAt(column, row) do
        brush.drawImage(images(draw.texture), tile.x, tile.y, tile.width, tile.height,
          (column * layer.tileWidth).toDouble, (row * layer.tileHeight).toDouble, tile.width, tile.height)
      made
    })

private object Canvases:
  def create(width: Int, height: Int): html.Canvas =
    val canvas = dom.document.createElement("canvas").asInstanceOf[html.Canvas]
    canvas.width = width
    canvas.height = height
    canvas

  def pen(canvas: html.Canvas): dom.CanvasRenderingContext2D =
    val context = canvas.getContext("2d")
    if context == null then throw IllegalStateException("Canvas 2D is not available in this browser.")
    context.asInstanceOf[dom.CanvasRenderingContext2D]

  def css(color: Color): String = s"rgb(${color.red},${color.green},${color.blue})"
