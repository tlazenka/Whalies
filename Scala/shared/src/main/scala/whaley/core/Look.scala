package whaley.core

import whaley.cocos.*

/** What a thing on screen is. */
enum Part extends Role:
  case Painting, Tiles
  /** With the frame of its animation, 0 to 2. */
  case OfWhale(frame: Int)
  /** With its place among the level's flames. */
  case Flame(index: Int)
  case Spout, Scanlines, Water
  /** Beside the title of a finished game. */
  case TitleBubble

/** What the look keeps of a level on screen. */
private final class LookedAt(val game: GameLayer):
  private val face = WhaleFace(game.whale.middle)
  private var updates = 0
  /** The flames' clock. */
  private var danced = 0.0
  val trail: JumpTrail = JumpTrail(game)

  def expression: Expression = face.expression
  def dance: Double = danced

  def watch(isMotionReduced: Boolean): Unit =
    if updates != game.updates then
      updates = game.updates
      if !game.stage.isDead && !game.stage.hasWon then danced = FlameDance.advance(danced, game.news.seconds)
      trail.watch(isMotionReduced)
      face.watch(game)

/** The look of 2026: the same game with today's pictures. The app plays the game of 2010 and lists what that one drew;
  * this looks on, and hands out the list as it looks today. Call `watch` after the app is made and after every
  * refresh. The counterpart of the C engine's presentation/whaley_look.c, whose pictures it has to repeat exactly.
  */
final class Look:
  /** For players who asked their system for less motion: the flames stand still, and nothing trails from the whale. */
  var isMotionReduced: Boolean = false

  private var levels: Vector[LookedAt] = Vector()

  def watch(app: WhaleyApp): Unit =
    levels = app.levelsOnScreen.map(game => levels.find(level => level.game eq game).getOrElse(LookedAt(game)))
    levels.foreach(level => level.watch(isMotionReduced))

  /** Its images are Look.images. */
  def draws(app: WhaleyApp): DrawList =
    val out = DrawList()
    repaint(app.draws.items, out)
    out

  private def repaint(draws: Vector[Draw], out: DrawList): Unit =
    // Where the levels' maps are, by the numbers of their scenes.
    val maps = draws.collect { case Draw.Tiles(patch, _, _) => (patch.group, patch.transform) }.toMap
    draws.foreach:
      case Draw.Cut(grid, scene, group) =>
        val part = DrawList(group)
        repaint(scene, part)
        out += Draw.Cut(grid, part.items, group)
      case tiles: Draw.Tiles => out += tiles.copy(texture = Look.replacement(tiles.texture))
      case Draw.Fill(patch) if patch.role.contains(Part.Water) => out += Draw.Fill(patch.copy(alpha = 64))
      case fill: Draw.Fill => out += fill
      case image: Draw.Image => repaintImage(image, maps, out)

  private def repaintImage(image: Draw.Image, maps: Map[Int, Transform], out: DrawList): Unit =
    val patch = image.patch
    (patch.role, levels.find(level => level.game.sceneNumber == patch.group), maps.get(patch.group)) match
      case (Some(Part.TitleBubble), _, _) => ()
      case (Some(Part.Painting), Some(level), Some(map)) =>
        // Behind everything on the map, whose place is not known before the list gets there.
        out += image
        level.trail.draw(out.of(patch.group), map)
      case (Some(Part.OfWhale(frame)), Some(level), _) =>
        val source = Rect(((frame * 9 + level.expression.gaze) * 32).toDouble, (level.expression.face.ordinal * 32).toDouble, 32.0, 32.0)
        out += image.copy(texture = Look.faces(image.texture), source = source)
      case (Some(Part.Flame(index)), Some(level), Some(map)) =>
        out += image.copy(texture = Look.replacement(image.texture), patch = turned(patch, index, level, map))
      case (Some(Part.Spout), Some(_), _) => out += image.copy(texture = Look.replacement(image.texture))
      case (Some(Part.Scanlines), Some(_), _) => out += image.copy(patch = patch.copy(alpha = 128))
      case _ => out += image

  /** A flame keeps its place, size and brightness; how it is turned is the dance's. The map is never scaled. */
  private def turned(patch: Patch, index: Int, level: LookedAt, map: Transform): Patch =
    val flame = level.game.flames(index)
    val pose = if isMotionReduced then FlameDance.Still else FlameDance.pose(index, level.dance)
    val c = Look.cosines((pose.clockwiseSteps + 12) % 12)
    val s = Look.cosines((pose.clockwiseSteps + 21) % 12)
    val x = flame.position.x + pose.offsetX
    val y = flame.position.y
    val left = -patch.width.toDouble / 2.0
    val bottom = -patch.height.toDouble / 2.0
    patch.copy(transform = Transform(c, -s, s, c, map.tx + x + (c * left + s * bottom), map.ty + y + (-s * left + c * bottom)))

object Look:
  /** Of the twelve ways a flame can be turned. */
  private val cosines = Vector(1.0, 0.8660254037844386, 0.5, 0.0, -0.5, -0.8660254037844386, -1.0, -0.8660254037844386, -0.5, 0.0, 0.5,
    0.8660254037844386)

  private val newImages = Vector("whaleland-tileset.png", "whaleland-tileset2.png", "whaleland-tileset3.png", "whaleland-flame01.png",
    "whaleland-flame02.png", "whaleland-spout.png", "whaley-expressions.png", "whaley-win-expressions.png")

  /** The names of all images: the game's, by Texture.index, and today's after them. */
  val images: Vector[String] = GameData.textures.map(texture => texture.file) ++ newImages

  /** Two on the game's list never show: the tiles of the map's invisible layer, and credits it does without. */
  def isShown(index: Int): Boolean = images(index) != "meta_tileset.png" && images(index) != "credits.png"

  /** Tiles, and the sheets of faces, whose cells touch, are painted pixel by pixel; all others are smoothed. */
  def isUnsmoothed(index: Int): Boolean = images(index).contains("tileset") || images(index).contains("expressions")

  /** "whaleland-x" takes the place of "x". */
  private def replacement(index: Int): Int =
    val today = images.indexOf("whaleland-" + images(index))
    if today >= 0 then today else index

  private def faces(index: Int): Int =
    images.indexOf(if index == GameData.PlayerWinSheet.index then "whaley-win-expressions.png" else "whaley-expressions.png")
