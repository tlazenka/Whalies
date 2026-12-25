package whaley.cocos

import scala.collection.mutable.ArrayBuffer

class PainterSuite extends munit.FunSuite:
  /** Notes what it is asked to paint, with the corners it comes to: top left, top right and bottom right. */
  private final class Notes extends Surface:
    val lines: ArrayBuffer[String] = ArrayBuffer()

    private def corners(patch: Patch, place: Transform): String =
      val width = patch.width.toDouble
      val height = patch.height.toDouble
      Vector(Point.Zero, Point(width, 0.0), Point(width, height))
        .map(corner => place.applyTo(corner))
        .map(corner => s"${corner.x.toInt},${corner.y.toInt}")
        .mkString(" ")

    override def image(draw: Draw.Image, place: Transform): Unit = lines += s"image ${corners(draw.patch, place)}"
    override def fill(draw: Draw.Fill, place: Transform): Unit = lines += s"fill ${corners(draw.patch, place)}"
    override def tiles(draw: Draw.Tiles, place: Transform): Unit = lines += s"tiles ${corners(draw.patch, place)}"
    override def within(areas: Vector[Area])(paint: => Unit): Unit =
      lines += areas.map(area => s"${area.x},${area.y},${area.width},${area.height}").mkString("showing ", " ", "")
      paint
      lines += "end"

  /** 20 by 10 points at (30, 40) from the bottom left. */
  private val patch = Patch(0.0f, 0.0f, 20.0f, 10.0f, Transform.Identity.copy(tx = 30.0, ty = 40.0), Color.White, 255, None, 0)

  private def at(x: Double, y: Double): Patch = patch.copy(transform = Transform.Identity.copy(tx = x, ty = y))
  private def image(patch: Patch, flipX: Boolean = false, flipY: Boolean = false): Draw =
    Draw.Image(patch, 0, Rect(0.0, 0.0, 20.0, 10.0), flipX, flipY, isAdded = false)

  private def painted(draws: Draw*): Vector[String] =
    val list = DrawList()
    draws.foreach(draw => list += draw)
    val notes = Notes()
    Painter(100, 200).paint(list, notes)
    notes.lines.toVector

  test("the picture counts from its top left, and the top left corner of an image comes first"):
    assertEquals(painted(image(patch), Draw.Fill(patch)), Vector("image 30,150 50,150 50,160", "fill 30,150 50,150 50,160"))

  test("a mirrored image keeps its place, and its corners change sides"):
    assertEquals(painted(image(patch, flipX = true)), Vector("image 50,150 30,150 30,160"))
    assertEquals(painted(image(patch, flipY = true)), Vector("image 30,160 50,160 50,150"))

  test("a turned image is turned on the picture"):
    // A quarter turn to the left: what was right is up.
    val turned = patch.copy(transform = Transform(0.0, 1.0, -1.0, 0.0, 30.0, 40.0))
    assertEquals(painted(image(turned)), Vector("image 20,160 20,140 30,140"))

  test("what is off the picture, empty or cannot be seen is not painted"):
    val nothing = painted(image(at(-20.0, 40.0)), image(at(30.0, 200.0)), image(patch.copy(alpha = 0)), image(patch.copy(width = 0.0f)))
    assertEquals(nothing, Vector())
    assertEquals(painted(image(at(-19.5, 40.0))).length, 1)

  test("a scene shows in the tiles that are left of it"):
    // Tiles count column by column from the left, each from the bottom.
    val grid = Grid(columns = 2, rows = 4, order = Vector(2, 4, 5, 7, 0, 1, 3, 6), gone = 4)
    val scene = Vector(Draw.Fill(patch))
    assertEquals(painted(Draw.Cut(grid, scene, 0), image(patch)),
      Vector("showing 0,100,50,100 0,0,50,50 50,50,50,50", "fill 30,150 50,150 50,160", "end", "image 30,150 50,150 50,160"))
    assertEquals(painted(Draw.Cut(grid.copy(gone = 8), scene, 0), image(patch)).length, 1, "of a scene that is gone nothing is painted")

  test("a tile is found on its sheet, with a margin and gaps"):
    val layer = TileLayer(0, 2, 2, 32, 32, Array(1, 2, 0, 1), Texture(0, "tiles.png", 70, 36), 1, 2, 2)
    assertEquals(layer.sourceAt(0, 0), Some(Rect(2.0, 2.0, 32.0, 32.0)))
    assertEquals(layer.sourceAt(1, 0), Some(Rect(36.0, 2.0, 32.0, 32.0)))
    assertEquals(layer.sourceAt(0, 1), None)
    assertEquals(layer.sourceAt(1, 1), Some(Rect(2.0, 2.0, 32.0, 32.0)))
