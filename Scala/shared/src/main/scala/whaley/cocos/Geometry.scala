package whaley.cocos

/** CoreGraphics' shapes, in points; positions count from the bottom left. */
final case class Point(x: Double, y: Double):
  def +(other: Point): Point = Point(x + other.x, y + other.y)
  def -(other: Point): Point = Point(x - other.x, y - other.y)
  def *(factor: Double): Point = Point(x * factor, y * factor)

object Point:
  val Zero: Point = Point(0.0, 0.0)

final case class Size(width: Double, height: Double)

/** Each part from 0 to 255. */
final case class Color(red: Int, green: Int, blue: Int)

object Color:
  val White: Color = Color(255, 255, 255)
  val Black: Color = Color(0, 0, 0)

/** CGRect. The corner cases are the ones the recorded games were made with. */
final case class Rect(x: Double, y: Double, width: Double, height: Double):
  /** Its minimum edges are inside it, its maximum edges are not. */
  def contains(p: Point): Boolean =
    val r = standardized
    p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height

  /** Not when they only share an edge. */
  def intersects(other: Rect): Boolean =
    val a = standardized
    val b = other.standardized
    a.x + a.width > b.x && b.x + b.width > a.x && a.y + a.height > b.y && b.y + b.height > a.y

  private def standardized: Rect =
    Rect(if width < 0.0 then x + width else x, if height < 0.0 then y + height else y, math.abs(width), math.abs(height))

/** CGAffineTransform: x' = a x + c y + tx, y' = b x + d y + ty. */
final case class Transform(a: Double, b: Double, c: Double, d: Double, tx: Double, ty: Double):
  /** This one first, then the next. */
  def concat(next: Transform): Transform = Transform(
    a * next.a + b * next.c,
    a * next.b + b * next.d,
    c * next.a + d * next.c,
    c * next.b + d * next.d,
    tx * next.a + ty * next.c + next.tx,
    tx * next.b + ty * next.d + next.ty)

  def inverted: Transform =
    val det = a * d - b * c
    if det == 0.0 then this
    else Transform(d / det, -b / det, -c / det, a / det, (c * ty - d * tx) / det, (b * tx - a * ty) / det)

  def applyTo(p: Point): Point = Point(a * p.x + c * p.y + tx, b * p.x + d * p.y + ty)

object Transform:
  val Identity: Transform = Transform(1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
