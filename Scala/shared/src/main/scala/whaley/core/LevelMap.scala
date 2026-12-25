package whaley.core

import whaley.cocos.*

/** Whole numbers from text, as the generated tables hold them. */
object Tables:
  /** One digit a number. */
  def digits(text: String): Array[Int] =
    val out = new Array[Int](text.length)
    for i <- 0 until text.length do out(i) = text.charAt(i) - '0'
    out

  /** Numbers separated by single spaces. */
  def numbers(text: String): Vector[Int] =
    if text.isEmpty then Vector() else text.split(" ", -1).toVector.map(word => word.toInt)

/** A level as its TMX file has it. `cells` are the ids of its Meta layer, which the game goes by; `objects` are x, y and
  * 1 for a bubble, 2 for a coin; `flames` are x, y and phase. All from the bottom left.
  */
final class LevelMap(val tiles: TileLayer, val cells: Array[Int], val wall: Int, val ground: Int, objects: Vector[Int], flames: Vector[Int],
                     playerX: Int, playerY: Int, goalX: Int, goalY: Int):
  val width: Double = tiles.width.toDouble * tiles.tileWidth
  val height: Double = tiles.height.toDouble * tiles.tileHeight
  val start: Point = Point(playerX.toDouble, playerY.toDouble)
  val goal: Point = Point(goalX.toDouble, goalY.toDouble)

  /** Bubbles and coins, in the order in which they are on the map. Coins are known by their number. */
  val things: Vector[LevelThing] =
    var coins = 0
    for i <- (0 until objects.length by 3).toVector yield
      val at = Point(objects(i).toDouble, objects(i + 1).toDouble)
      if objects(i + 2) == 1 then LevelThing.OfBubble(at)
      else
        coins += 1
        LevelThing.OfCoin(at, coins - 1)

  /** Where flames are, and when they burn. */
  val fires: Vector[(Point, Burns)] =
    for i <- (0 until flames.length by 3).toVector yield (Point(flames(i).toDouble, flames(i + 1).toDouble), Burns.of(flames(i + 2)))

  /** +isAt:withTileMap:withLayer:withKey:withValue:withDx:withDy: whether one of the tiles a sprite of a tile's size
    * covers there is a wall, or ground.
    */
  def isAt(position: Point, id: Int, dx: Int, dy: Int): Boolean =
    val x = position.x + dx
    val y = position.y + dy
    val column = (x / tiles.tileWidth).toInt
    val row = ((height - y - 1.0) / tiles.tileHeight).toInt
    val right = if x.toInt % tiles.tileWidth != 0 && column < tiles.width - 1 then column + 1 else column
    val above = if y.toInt % tiles.tileHeight != 0 && row > 0 then row - 1 else row
    has(column, row, id) || has(right, row, id) || has(column, above, id) || has(right, above, id)

  /** The original does not check that the tile is on the map. Off it, there is none. */
  private def has(column: Int, row: Int, id: Int): Boolean =
    val place = column + row * tiles.width
    place >= 0 && place < cells.length && cells(place) == id

  def isLevelWithTile(y: Double): Boolean = y.toInt % tiles.tileHeight == 0

/** What a map says about a bubble or a coin: its bottom left corner. */
enum LevelThing:
  case OfBubble(at: Point)
  case OfCoin(at: Point, number: Int)
