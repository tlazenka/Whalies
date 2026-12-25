package whaley.cocos

/** An image, by its place in the game's list of them. */
final case class Texture(index: Int, file: String, width: Int, height: Int):
  /** All of it, as a sprite shows it. */
  def whole: SpriteFrame = SpriteFrame(file, this, 0.0, 0.0, width.toDouble, height.toDouble, 0.0, 0.0, width, height)

/** CCSpriteFrame: a part of a sheet, trimmed; `offsetX` and `offsetY` put it back where it was in the untrimmed picture,
  * whose size the sprite takes.
  */
final case class SpriteFrame(name: String, texture: Texture, x: Double, y: Double, width: Double, height: Double,
                             offsetX: Double, offsetY: Double, originalWidth: Int, originalHeight: Int):
  def source: Rect = Rect(x, y, width, height)

/** CCSprite */
class Sprite(director: Director) extends Node(director):
  private var showing: Option[SpriteFrame] = None
  var flipX: Boolean = false
  var flipY: Boolean = false

  anchor = Point(0.5, 0.5)

  def frame: Option[SpriteFrame] = showing

  /** -setDisplayFrame:, and with Texture.whole +spriteWithFile: */
  def show(frame: SpriteFrame): Unit =
    showing = Some(frame)
    size = Size(frame.originalWidth.toDouble, frame.originalHeight.toDouble)

  override protected[whaley] def draw(list: DrawList, transform: Transform): Unit =
    for frame <- showing do
      val offsetX = if flipX then -frame.offsetX else frame.offsetX
      val offsetY = if flipY then -frame.offsetY else frame.offsetY
      list += Draw.Image(
        patch((offsetX + (size.width - frame.width) / 2.0).toFloat, (offsetY + (size.height - frame.height) / 2.0).toFloat,
          frame.width.toFloat, frame.height.toFloat, transform, list),
        frame.texture.index, frame.source, flipX, flipY, isAdded = false)

/** What +spriteWithFile: answers for an image the app does not have: nil, which cocos2d adds to the children all the
  * same.
  */
final class MissingSprite(director: Director) extends Node(director):
  override protected def visitContents(list: DrawList, transform: Transform): Unit = ()

/** CCSpriteBatchNode: draws its sprites itself, without visiting them. */
class SpriteBatch(director: Director) extends Node(director):
  override protected def visitContents(list: DrawList, transform: Transform): Unit =
    sortChildren()
    for child <- children if child.isVisible do child.draw(list, child.nodeToParentTransform.concat(transform))

/** A letter in a bitmap font. */
final case class Glyph(code: Int, x: Int, y: Int, width: Int, height: Int, offsetX: Int, offsetY: Int, advance: Int)

final case class BitmapFont(texture: Texture, lineHeight: Int, glyphs: Vector[Glyph]):
  def glyph(letter: Char): Option[Glyph] = glyphs.find(glyph => glyph.code == letter.toInt)

/** CCLabelBMFont, as far as one line without kerning needs it: every letter is a sprite whose tag is its place in the
  * string.
  */
final class Label(director: Director, font: BitmapFont, firstText: String) extends SpriteBatch(director):
  private var written = ""

  isPassingColorOn = true
  anchor = Point(0.5, 0.5)
  text = firstText

  def text: String = written
  def text_=(newText: String): Unit =
    written = newText
    children.foreach(letter => letter.isVisible = false)
    if written.nonEmpty then layOut()

  private def layOut(): Unit =
    val glyphs = for place <- (0 until written.length).toVector; glyph <- font.glyph(written.charAt(place)) yield (place, glyph)
    var x = 0
    for (place, glyph) <- glyphs do
      val letter = letterAt(place)
      letter.isVisible = true
      letter.show(SpriteFrame("", font.texture, glyph.x.toDouble, glyph.y.toDouble, glyph.width.toDouble, glyph.height.toDouble, 0.0, 0.0,
        glyph.width, glyph.height))
      val drop = font.lineHeight - glyph.offsetY
      letter.position = Point(x.toDouble + glyph.offsetX + glyph.width.toDouble * 0.5, drop - glyph.height.toDouble * 0.5)
      x += glyph.advance
    // A last letter that is wider than its advance still fits.
    val overhang = glyphs.lastOption.fold(0)((_, last) => math.max(0, last.width - last.advance))
    size = Size((x + overhang).toDouble, font.lineHeight.toDouble)

  private def letterAt(place: Int): Sprite = childByTag(place) match
    case Some(letter: Sprite) => letter
    case _ =>
      val fresh = Sprite(director)
      fresh.tag = place
      add(fresh, place)
      fresh.passColorOn(shownColor)
      fresh.passOpacityOn(shownOpacity)
      fresh

/** The visible layer of a CCTMXTiledMap. Tile ids count from `firstId` and start with the top row; 0 is no tile. */
final class TileLayer(val index: Int, val width: Int, val height: Int, val tileWidth: Int, val tileHeight: Int,
                      ids: Array[Int], val texture: Texture, firstId: Int, spacing: Int, margin: Int):
  private val tilesInRow = (texture.width - margin * 2 + spacing) / (tileWidth + spacing)

  /** The part of the tile set that shows in a cell, counted from the top left one, if there is a tile. */
  def sourceAt(column: Int, row: Int): Option[Rect] =
    val tile = ids(row * width + column) - firstId
    if tile < 0 then None
    else Some(Rect((tile % tilesInRow * (tileWidth + spacing) + margin).toDouble,
      (tile / tilesInRow * (tileHeight + spacing) + margin).toDouble, tileWidth.toDouble, tileHeight.toDouble))

/** CCTMXTiledMap */
final class TileMap(director: Director, layer: TileLayer) extends Node(director):
  size = Size((layer.width * layer.tileWidth).toDouble, (layer.height * layer.tileHeight).toDouble)

  override protected[whaley] def draw(list: DrawList, transform: Transform): Unit =
    list += Draw.Tiles(patch(0.0f, 0.0f, size.width.toFloat, size.height.toFloat, transform, list), layer, layer.texture.index)
