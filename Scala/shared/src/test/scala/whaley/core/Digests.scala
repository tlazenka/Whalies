package whaley.core

import java.lang.Double.doubleToLongBits
import java.lang.Float.floatToIntBits
import whaley.cocos.*

/** Many numbers in one: the digests that the recordings have in them. */
object Digest:
  private val Start: Long = -3750763034362895579L // FNV-1a's 14695981039346656037
  private[core] val Prime: Long = 1099511628211L

  /** FNV-1a over the lowest `count` bytes, the lowest first. */
  private def bytes(start: Long, value: Long, count: Int): Long =
    var h = start
    for i <- 0 until count do h = (h ^ ((value >>> (8 * i)) & 255L)) * Prime
    h

  /** Of a text whose characters are all single bytes. */
  def ofText(text: String): Long =
    var h = Start
    for i <- 0 until text.length do h = (h ^ text.charAt(i).toLong) * Prime
    h

  def hex(value: Long): String =
    val digits = java.lang.Long.toHexString(value)
    "0" * (16 - digits.length) + digits

  /** Every number of every particle. The original has some more than the port, which are the same for all of them. */
  def ofParticles(particles: Vector[Particle]): Long =
    var h = Start
    def double(x: Double): Unit = h = bytes(h, doubleToLongBits(x), 8)
    def float(x: Float): Unit = h = bytes(h, floatToIntBits(x).toLong, 4)
    for particle <- particles do
      double(particle.position.x)
      double(particle.position.y)
      double(particle.start.x)
      double(particle.start.y)
      // Its colour, white, and how that changes.
      for _ <- 0 until 3 do float(1.0f)
      float(particle.alpha)
      for _ <- 0 until 3 do float(0.0f)
      float(particle.alphaChange)
      float(particle.size)
      float(particle.sizeChange)
      // How it is turned, and how that changes.
      for _ <- 0 until 2 do float(0.0f)
      double(particle.timeToLive)
      double(particle.direction.x)
      double(particle.direction.y)
      // What pulls at it.
      for _ <- 0 until 2 do float(0.0f)
    h

/** Everything that is drawn, frame after frame: fold_list() in the C core's tests/replay.c, whose digests are in
  * tests/pictures.txt. There, the list of a frame is flat, and a scene that is cut into tiles lies between two marks.
  */
final class PictureDigest:
  private var h = 0L

  def hex: String = Digest.hex(h)

  def add(list: DrawList): Unit =
    val count = addAll(list.items)
    word(count.toLong)

  /** Gives how many things that are on the flat list. */
  private def addAll(draws: Vector[Draw]): Int =
    var count = draws.length
    draws.foreach:
      case Draw.Image(patch, texture, source, flipX, flipY, isAdded) =>
        val flags = (if flipX then 1 else 0) + (if flipY then 2 else 0) + (if isAdded then 4 else 0)
        addThing(0, texture, source, patch, flags, -1)
      case Draw.Fill(patch) => addThing(1, -1, PictureDigest.NoSource, patch, 0, -1)
      case Draw.Tiles(patch, layer, texture) => addThing(2, texture, PictureDigest.NoSource, patch, 0, layer.index)
      case Draw.Cut(grid, scene, group) =>
        addMark(3, group)
        pair(grid.columns, grid.rows)
        grid.shown.foreach(isShown => word(if isShown then 1L else 0L))
        count += addAll(scene) + 1
        addMark(4, group)
    count

  private def addMark(kind: Int, group: Int): Unit =
    addThing(kind, -1, PictureDigest.NoSource, PictureDigest.NoPatch.copy(group = group), 0, -1)

  private def addThing(kind: Int, texture: Int, source: Rect, patch: Patch, flags: Int, tiles: Int): Unit =
    val t = patch.transform
    val color = patch.color
    pair(kind, texture)
    pair(source.x.toFloat, source.y.toFloat)
    pair(source.width.toFloat, source.height.toFloat)
    pair(patch.x, patch.y)
    pair(patch.width, patch.height)
    word(doubleToLongBits(t.a))
    word(doubleToLongBits(t.b))
    word(doubleToLongBits(t.c))
    word(doubleToLongBits(t.d))
    word(doubleToLongBits(t.tx))
    word(doubleToLongBits(t.ty))
    pair(((color.red * 256 + color.green) * 256 + color.blue) * 256 + patch.alpha, flags + PictureDigest.numberOf(patch.role))
    pair(tiles, patch.group)

  private def word(value: Long): Unit =
    h = (h ^ value) * Digest.Prime
    h = h ^ (h >>> 32)

  private def pair(high: Int, low: Int): Unit = word((high.toLong << 32) | (low.toLong & 4294967295L))
  private def pair(high: Float, low: Float): Unit = pair(floatToIntBits(high), floatToIntBits(low))

object PictureDigest:
  private val NoSource = Rect(0.0, 0.0, 0.0, 0.0)
  private val NoPatch = Patch(0.0f, 0.0f, 0.0f, 0.0f, Transform.Identity, Color.White, 255, None, 0)

  /** The role's number in the C core 256 times, and its index 65536 times. */
  private def numberOf(role: Option[Role]): Int = role match
    case Some(Part.Painting) => 256
    case Some(Part.Tiles) => 2 * 256
    case Some(Part.OfWhale(frame)) => 3 * 256 + frame * 65536
    case Some(Part.Flame(index)) => 4 * 256 + index * 65536
    case Some(Part.Spout) => 5 * 256
    case Some(Part.Scanlines) => 6 * 256
    case Some(Part.Water) => 7 * 256
    case Some(Part.TitleBubble) => 8 * 256
    case _ => 0
