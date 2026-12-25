package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** Whole pixels of the picture, from its top left. */
final case class Area(x: Int, y: Int, width: Int, height: Int)

/** What a platform paints a game with. The picture is as large as the game's screen, one pixel for each point, and its
  * origin is at the top left.
  *
  * Everything is a rectangle from (0, 0) to the patch's width and height, its own top left and bottom right; `place` takes it
  * to the picture, and mirrors what is mirrored.
  */
trait Surface:
  /** The part `source` of an image, laid on the rectangle. */
  def image(draw: Draw.Image, place: Transform): Unit
  /** A map, whole; TileLayer.sourceAt has the tiles. They meet, and nothing may show between them. */
  def tiles(draw: Draw.Tiles, place: Transform): Unit
  def fill(draw: Draw.Fill, place: Transform): Unit
  /** What `paint` does shows in these areas only, which do not overlap. */
  def within(areas: Vector[Area])(paint: => Unit): Unit

/** Paints a frame, from the back to the front. */
final class Painter(width: Int, height: Int):
  def paint(list: DrawList, surface: Surface): Unit = paintAll(list.items, surface)

  private def paintAll(draws: Vector[Draw], surface: Surface): Unit =
    draws.foreach:
      case image: Draw.Image =>
        for place <- placeOf(image.patch, image.flipX, image.flipY) do surface.image(image, place)
      case fill: Draw.Fill =>
        for place <- placeOf(fill.patch) do surface.fill(fill, place)
      case tiles: Draw.Tiles =>
        for place <- placeOf(tiles.patch) do surface.tiles(tiles, place)
      case Draw.Cut(grid, scene, _) =>
        val areas = shownAreas(grid)
        if areas.nonEmpty then surface.within(areas)(paintAll(scene, surface))

  /** From the rectangle's top left corner down, where the game counts up from the bottom left of the screen. Nothing if there is
    * nothing to see on the picture: most of a level is off the screen.
    */
  private def placeOf(patch: Patch, flipX: Boolean = false, flipY: Boolean = false): Option[Transform] =
    val t = patch.transform
    val w = patch.width.toDouble
    val h = patch.height.toDouble
    val left = patch.x.toDouble
    val top = patch.y.toDouble + h
    val corner = Point(t.a * left + t.c * top + t.tx, height - (t.b * left + t.d * top + t.ty))
    val across = if flipX then Point(-t.a, t.b) else Point(t.a, -t.b)
    val down = if flipY then Point(t.c, -t.d) else Point(-t.c, t.d)
    // A mirrored image begins at its other side.
    val x = corner.x + (if flipX then t.a * w else 0.0) + (if flipY then -t.c * h else 0.0)
    val y = corner.y + (if flipX then -t.b * w else 0.0) + (if flipY then t.d * h else 0.0)
    val place = Transform(across.x, across.y, down.x, down.y, x, y)
    if patch.alpha > 0 && w > 0.0 && h > 0.0 && isOnPicture(place, w, h) then Some(place) else None

  private def isOnPicture(at: Transform, w: Double, h: Double): Boolean =
    val left = at.tx + math.min(0.0, at.a * w) + math.min(0.0, at.c * h)
    val right = at.tx + math.max(0.0, at.a * w) + math.max(0.0, at.c * h)
    val top = at.ty + math.min(0.0, at.b * w) + math.min(0.0, at.d * h)
    val bottom = at.ty + math.max(0.0, at.b * w) + math.max(0.0, at.d * h)
    right > 0.0 && left < width && bottom > 0.0 && top < height

  /** The tiles of the grid that show. Neighbours in a column are one area. */
  private def shownAreas(grid: Grid): Vector[Area] =
    val shown = grid.shown
    val stepX = width.toDouble / grid.columns
    val stepY = height.toDouble / grid.rows
    val areas = ArrayBuffer[Area]()
    for column <- 0 until grid.columns do
      val left = Painter.edge(column * stepX)
      val right = Painter.edge((column + 1) * stepX)
      var row = 0
      while row < grid.rows do
        var end = row
        while end < grid.rows && shown(column * grid.rows + end) do end += 1
        val bottom = Painter.edge(row * stepY)
        val top = Painter.edge(end * stepY)
        if right > left && top > bottom then areas += Area(left, height - top, right - left, top - bottom)
        row = end + 1
    areas.toVector

object Painter:
  /** A pixel belongs to the tile that has its middle, as a graphics chip decides it. */
  private def edge(value: Double): Int = math.ceil(value - 0.5).toInt
