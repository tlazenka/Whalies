package whaley.core

import whaley.cocos.*

/** The star in the corner of the window, beside the game or over it, which makes the whale invincible. It does not grow with the
  * window. Both front ends draw it in an icon of 24 by 24, and it takes presses in points of the window.
  */
object InvincibilityToggle:
  val Side: Double = 44.0
  val IconSide: Double = 24.0
  val Star: Vector[Point] = Vector(Point(12.0, 2.0), Point(15.09, 8.26), Point(22.0, 9.27), Point(17.0, 14.14), Point(18.18, 21.02),
    Point(12.0, 17.77), Point(5.82, 21.02), Point(7.0, 14.14), Point(2.0, 9.27), Point(8.91, 8.26))
  private val Margin = 8.0

  def bounds(window: Size): Rect =
    Rect(math.max(0.0, window.width - Margin - Side), math.max(0.0, window.height - Margin - Side), Side, Side)

  def isAt(point: Point, window: Size): Boolean =
    point.x < window.width && point.y < window.height && bounds(window).contains(point)
