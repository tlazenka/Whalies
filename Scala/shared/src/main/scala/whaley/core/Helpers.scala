package whaley.core

import whaley.cocos.*

/** A round thing: a bubble, a flame, a coin, the goal. Its sprite's position is its middle. */
final case class Circle(middle: Point, radius: Double)

/** Helpers.m */
object Helpers:
  def circle(sprite: Node): Circle = Circle(sprite.position, sprite.scaledWidth / 2.0)

  /** From the sprite's position, which has to be its bottom left corner. */
  def bounds(sprite: Node): Rect = Rect(sprite.position.x, sprite.position.y, sprite.scaledWidth, sprite.scaledHeight)

  def distanceSquared(a: Point, b: Point): Double =
    val dx = b.x - a.x
    val dy = b.y - a.y
    dx * dx + dy * dy

  private def clamp(value: Double, low: Double, high: Double): Double =
    if value < low then low else if value > high then high else value

  /** Does the circle get to the rectangle? The game makes most things a bit larger or smaller than they look. */
  def touch(rect: Rect, circle: Circle, radius: Int, width: Int = 0, height: Int = 0): Boolean =
    val reach = circle.radius + radius
    val x = clamp(circle.middle.x, rect.x - width, rect.x + rect.width + width - 1.0)
    val y = clamp(circle.middle.y, rect.y - height, rect.y + rect.height + height - 1.0)
    distanceSquared(circle.middle, Point(x, y)) < reach * reach

  /** A finger is a point wide. */
  def touch(finger: Point, circle: Circle, radius: Int): Boolean = touch(Rect(finger.x, finger.y, 1.0, 1.0), circle, radius)

  def overlap(one: Circle, other: Circle): Boolean =
    math.sqrt(distanceSquared(one.middle, other.middle)) < one.radius + other.radius
