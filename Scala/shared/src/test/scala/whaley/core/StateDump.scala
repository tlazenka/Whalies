package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*

/** Takes the state of the game item by item. */
trait StateSink:
  def text(key: String, value: String): Unit
  def int(key: String, value: Int): Unit
  def bool(key: String, value: Boolean): Unit
  def double(key: String, value: Double): Unit
  def float(key: String, value: Float): Unit
  def doubles(key: String, values: Vector[Double]): Unit
  /** The original has a number there that it will not look at again before it writes another one. The port has none. */
  def asleep(key: String): Unit

/** Everything the recordings hold, under the names they have for it: the counterpart of the C core's wy_dump.c. */
final class StateDump(app: WhaleyApp, sink: StateSink):
  /** Scenes are numbered in the order in which they are first met. */
  private val scenes: ArrayBuffer[Node] = ArrayBuffer()

  def write(): Unit =
    val director = app.director
    sink.bool("dir.paused", director.isPaused)
    sink.int("rng.n", director.random.calls)
    sink.text("scene", describe(director.scene))
    writeScene(director.scene)
    sink.bool("td.on", director.touches.isEnabled)
    sink.text("td.h", director.touches.asked.map(layer => handler(layer)).mkString(" "))
    writeState(app.state)

  // ---- scenes ----

  private def number(scene: Node): Int =
    if !scenes.contains(scene) then scenes += scene
    scenes.indexOf(scene)

  private def describe(scene: Scene): String = scene match
    case change: SceneChange =>
      val outgoing = describe(change.outgoing)
      s"($outgoing>${describe(change.incoming)})"
    case _ => s"s${number(scene)}"

  /** A layer that takes touches, and where it is. */
  private def handler(layer: Layer): String =
    val what = layer match
      case _: MainMenu => "menu"
      case _: GameLayer => "game"
      case _: Bar => "hud"
      case _ => "win"
    val top = topOf(layer)
    if scenes.contains(top) then s"s${number(top)}.$what" else s"detached.$what"

  private def topOf(node: Node): Node = node.parent.fold(node)(parent => topOf(parent))

  private def writeScene(scene: Scene): Unit = scene match
    case change: SceneChange =>
      writeScene(change.outgoing)
      writeScene(change.incoming)
    case menu: MainMenu =>
      val s = begin(menu)
      writeMenu(s, menu)
    case level: LevelScene =>
      val s = begin(level)
      sink.int(s + "scene.kids", level.children.length)
      sink.bool(s + "scene.v", level.isVisible)
      writeLevel(s, level.game)
    case _ => throw IllegalStateException("The game has no such scene")

  /** What its items begin with. */
  private def begin(scene: Scene): String =
    val s = s"s${number(scene)}."
    scene.grid.foreach(grid => sink.text(s + "grid", flags(grid.shown)))
    s

  // ---- nodes ----

  private def flags(values: Vector[Boolean]): String = values.map(value => if value then "1" else "0").mkString

  private def writePoint(key: String, point: Point): Unit =
    sink.double(key + "x", point.x)
    sink.double(key + "y", point.y)

  private def writeSize(key: String, size: Size): Unit =
    sink.double(key + "w", size.width)
    sink.double(key + "h", size.height)

  private def writeColor(key: String, node: Node): Unit =
    val color = node.color
    sink.text(key, s"${color.red},${color.green},${color.blue}")

  private def writeFrame(key: String, sprite: Sprite): Unit =
    for frame <- sprite.frame do
      sink.text(key, s"${frame.x.toInt},${frame.y.toInt},${frame.width.toInt},${frame.height.toInt}")

  private def writePlace(key: String, node: Node): Unit =
    writePoint(key + ".", node.position)
    sink.bool(key + ".v", node.isVisible)

  private def writeIcon(key: String, sprite: Sprite): Unit =
    writePlace(key, sprite)
    writeFrame(key + ".fr", sprite)

  private def writeLabel(key: String, label: Label): Unit =
    writePlace(key, label)
    sink.text(key + ".s", label.text)
    writeSize(key + ".", label.size)
    writePoint(key + ".a", label.anchor)

  // ---- a level ----

  private def writeLevel(s: String, game: GameLayer): Unit =
    sink.text(s + "kind", "game")
    sink.int(s + "level", game.level.number)
    sink.bool(s + "running", game.isRunning)
    sink.bool(s + "touch", game.isTouchEnabled)
    writePoint(s, game.position)
    sink.int(s + "kids", game.children.length)
    sink.bool(s + "water", game.isUnderWater)
    sink.bool(s + "inf", game.hasInfiniteBubbles)
    sink.bool(s + "amb", game.allowsMiddleBounce)
    sink.int(s + "db", game.defaultBounces)
    sink.int(s + "map.w", game.map.tiles.width)
    sink.int(s + "map.h", game.map.tiles.height)

    sink.bool(s + "paused", game.stage.isPaused)
    sink.int(s + "phase", if game.turn == Burns.Odd then 180 else 0)
    writeFinger(s, game.finger)
    writeWhale(s, game)
    writeBubbles(s, game.bubbles)
    writeFlames(s, game.flames)
    writeCoins(s, game.coinsLeft)

    writePoint(s + "goal.", game.goal.position)
    sink.bool(s + "goal.in", game.goal.parent.nonEmpty)
    sink.bool(s + "sp.v", game.spoutSheet.isVisible)
    writePoint(s + "sp.", game.spout.position)
    writeFrame(s + "sp.fr", game.spout)

    sink.bool(s + "hud", game.panels.nonEmpty)
    sink.bool(s + "win", game.panels.nonEmpty)
    for panels <- game.panels do
      writeBar(s + "hud.", panels.bar)
      writeScore(s + "win.", panels.score)

  private def writeFinger(s: String, finger: Finger): Unit = finger match
    case Finger.Resting(at) =>
      sink.bool(s + "ts", true)
      writePoint(s + "cl.", at)
    case Finger.Up | Finger.Moving =>
      sink.bool(s + "ts", false)
      sink.asleep(s + "cl.x")
      sink.asleep(s + "cl.y")

  private def writeWhale(s: String, game: GameLayer): Unit =
    val whale = game.whale
    writePoint(s + "p.", game.sprite.position)
    sink.double(s + "p.w", game.sprite.scaledWidth)
    sink.double(s + "p.h", game.sprite.scaledHeight)
    sink.bool(s + "p.fx", game.sprite.flipX)
    sink.bool(s + "p.fy", game.sprite.flipY)
    writeColor(s + "p.col", game.sprite)
    writeFrame(s + "p.fr", game.sprite)
    sink.bool(s + "p.dead", game.stage.isDead)
    sink.bool(s + "p.won", game.stage.hasWon)

    sink.int(s + "p.am", whale.air.ordinal)
    sink.int(s + "p.ya", whale.air.stride)
    // The direction of a jump, which is always up.
    sink.int(s + "p.jd", 1)
    val leap = whale.air match
      case Air.Rising(leap, _) => Some(leap)
      case Air.Sinking(leap, _) => Some(leap)
      case Air.Grounded(_) | Air.Falling(_) => None
    leap match
      case Some(Leap(from, room)) =>
        sink.double(s + "p.gy", from)
        sink.double(s + "cf", room)
      case None =>
        sink.asleep(s + "p.gy")
        sink.asleep(s + "cf")

    whale.sideways match
      case Sideways.Towards(x, step) =>
        sink.bool(s + "p.lat", true)
        sink.double(s + "p.dx", x)
        sink.int(s + "p.xa", step)
      case Sideways.Still =>
        sink.bool(s + "p.lat", false)
        sink.asleep(s + "p.dx")
        sink.asleep(s + "p.xa")
    sink.asleep(s + "p.dy")

  private def writeBubbles(s: String, bubbles: Vector[Bubble]): Unit =
    sink.int(s + "nb", bubbles.length)
    sink.int(s + "b.n", bubbles.length)
    for (bubble, i) <- bubbles.zipWithIndex do
      val b = s"${s}b$i."
      writePoint(b, bubble.position)
      sink.float(b + "sx", bubble.scaleX)
      sink.float(b + "sy", bubble.scaleY)
      writeColor(b + "col", bubble)
      sink.bool(b + "in", bubble.parent.nonEmpty)
      sink.bool(b + "fz", !bubble.isGrowing)
      sink.bool(b + "mv", bubble.isHeld)
      bubble.state match
        case BubbleState.Growing(bounces) => writeLoose(b, bounces)
        case BubbleState.Resting(bounces) => writeLoose(b, bounces)
        case BubbleState.Held(bounces, grip) =>
          sink.int(b + "bl", bounces)
          writePoint(b + "r", grip)
        case BubbleState.Burst => throw IllegalStateException("A bubble that has burst is still there")

  private def writeLoose(b: String, bounces: Int): Unit =
    sink.int(b + "bl", bounces)
    sink.asleep(b + "rx")
    sink.asleep(b + "ry")

  private def writeFlames(s: String, flames: Vector[Flame]): Unit =
    sink.int(s + "h.n", flames.length)
    for (flame, i) <- flames.zipWithIndex do
      val h = s"${s}h$i."
      writePoint(h, flame.position)
      sink.int(h + "ph", flame.burns match
        case Burns.Always => -1
        case Burns.Odd => 180
        case Burns.Even => 0)
      sink.bool(h + "act", flame.isBurning)
      sink.int(h + "op", flame.opacity)
      writeColor(h + "col", flame)
      sink.float(h + "rot", flame.rotation)

  private def writeCoins(s: String, coins: Vector[Coin]): Unit =
    sink.int(s + "c.n", coins.length)
    for (coin, i) <- coins.zipWithIndex do
      val c = s"${s}c$i."
      sink.int(c + "tag", coin.number)
      writePoint(c, coin.position)
      writeFrame(c + "fr", coin)

  private def writeBar(b: String, bar: Bar): Unit =
    sink.bool(b + "touch", bar.isTouchEnabled)
    sink.bool(b + "running", bar.isRunning)
    writePoint(b, bar.position)
    writeSize(b, bar.size)
    writeLabel(b + "name", bar.name)
    writeLabel(b + "score", bar.coins)
    writeLabel(b + "resume", bar.goOn)
    writeLabel(b + "quit", bar.quit)
    writeLabel(b + "warn", bar.warning)
    writeIcon(b + "coin", bar.coin)
    writeIcon(b + "pq", bar.quitWhale)
    writeIcon(b + "pr", bar.goOnWhale)

  private def writeScore(w: String, score: ScoreScreen): Unit =
    // The recordings have this one without a dot.
    sink.bool(w + "v", score.isVisible)
    sink.bool(w + "touch", score.isTouchEnabled)
    sink.bool(w + "running", score.isRunning)
    sink.int(w + "kids", score.children.length)
    for (line, i) <- (Vector(score.name, score.push) ++ score.lines).zipWithIndex do writeLabel(s"${w}l${i + 1}", line)

  // ---- the menu ----

  private def writeMenu(s: String, menu: MainMenu): Unit =
    sink.text(s + "kind", "menu")
    sink.bool(s + "running", menu.isRunning)
    sink.bool(s + "touch", menu.isTouchEnabled)
    writePoint(s, menu.position)
    sink.bool(s + "won", menu.hasWonGame)
    writeGesture(s, menu.gesture)
    writeTitle(s, menu.title)
    for (picture, i) <- menu.pictures.zipWithIndex do writePicture(s"${s}i${i + 1}.", picture)

    sink.bool(s + "xb.v", menu.extraBounceBubble.isVisible)
    writePoint(s + "xb.", menu.extraBounceBubble.position)
    sink.bool(s + "bubble", menu.titleBubble.nonEmpty)
    menu.titleBubble.foreach(bubble => writePoint(s + "bubble.", bubble.position))

    val children = menu.children.toVector
    val names = children.map(child => shortName(menu, child))
    sink.int(s + "kids", children.length)
    sink.text(s + "order", names.mkString(" "))
    // The painting that was opened last, which stays where it is after it has been closed.
    val opened = children.zip(names).filter((_, name) => name == "Z").lastOption
    sink.bool(s + "z", opened.nonEmpty)
    for (painting, _) <- opened do
      sink.bool(s + "z.in", painting.parent.nonEmpty)
      sink.int(s + "z.op", painting.opacity)
      writeSize(s + "z.", painting.size)
    val clouds = children.collect { case dust: ParticleSpray => dust }
    sink.int(s + "ps.n", clouds.length)
    for (dust, i) <- clouds.zipWithIndex do writeDust(s"${s}ps$i.", dust)

  private def writeGesture(s: String, gesture: Gesture): Unit =
    val level = gesture match
      case Gesture.Pressing(level, _) => level
      case Gesture.Strayed(level) => level
      case Gesture.Idle | Gesture.Looking(_) => -1
    sink.int(s + "cur", level)
    gesture match
      case Gesture.Pressing(_, _) =>
        sink.bool(s + "zs", true)
        sink.bool(s + "ztouch", true)
      case _ =>
        sink.bool(s + "zs", false)
        sink.asleep(s + "ztouch")
    sink.bool(s + "zoom", gesture match
      case Gesture.Looking(_) => true
      case _ => false)

  private def writeTitle(s: String, title: Label): Unit =
    writeLabel(s + "title", title)
    sink.int(s + "title.op", title.opacity)
    sink.int(s + "title.n", title.children.length)
    for i <- 0 until title.children.length do
      title.childByTag(i) match
        case Some(letter: Sprite) =>
          val t = s"${s}t$i"
          writeIcon(t, letter)
          writeSize(t + ".", letter.size)
          sink.int(t + ".op", letter.opacity)
        case _ => throw IllegalStateException("The title lacks a letter")

  private def writePicture(p: String, picture: Node): Unit =
    writePoint(p, picture.position)
    writeSize(p, picture.size)
    sink.float(p + "sx", picture.scaleX)
    sink.float(p + "sy", picture.scaleY)
    sink.float(p + "rot", picture.rotation)
    sink.int(p + "kids", picture.children.length)
    sink.bool(p + "ov", picture.children.lastOption.exists(shade => shade.isVisible))

  private def shortName(menu: MainMenu, child: Node): String =
    val picture = menu.pictures.indexOf(child)
    child match
      case _ if picture >= 0 => s"I${picture + 1}"
      case _: MissingSprite => "-"
      case _: ParticleSpray => "P"
      case _ if child == menu.title => "T"
      case _ if child == menu.extraBounceBubble => "X"
      case _ if menu.titleBubble.contains(child) => "U"
      case _ => if child.anchor.x == 0.0 then "G" else "Z"

  private def writeDust(p: String, dust: ParticleSpray): Unit =
    writePoint(p, dust.position)
    sink.int(p + "n", dust.particles.length)
    sink.bool(p + "active", dust.isFlowing)
    val (elapsed, owed) = dust.times
    sink.float(p + "el", elapsed)
    sink.float(p + "ec", owed)
    sink.text(p + "h", Digest.hex(Digest.ofParticles(dust.particles)))
    var sum = Point.Zero
    var life = 0.0
    for particle <- dust.particles do
      sum = sum + particle.position
      life += particle.timeToLive
    sink.doubles(p + "sum", Vector(sum.x, sum.y, life))

  // ---- what is saved ----

  private def writeState(state: GameState): Unit =
    sink.int("gs.levelsAchieved", state.levelsAchieved)
    sink.bool("gs.hasExtraBounce", state.hasExtraBounce)
    sink.bool("gs.transparentCredits", state.transparentCredits)
    sink.text("gs.title", flags(state.poppedLetters.toVector))
    sink.int("gs.levels", state.levels.length)
    val (levels, rest) = state.levels.splitAt(GameState.NumLevels)
    levels.foreach(level => writeProgress(s"gs.l${level.number}.", level))
    sink.double("gs.restrot", rest.foldLeft(0.0)((sum, level) => sum * 7.0 + level.pictureRotation))

  private def writeProgress(l: String, level: Level): Unit =
    sink.int(l + "num", level.number)
    sink.int(l + "chk", level.checkpoint.getOrElse(-1))
    sink.int(l + "bub", level.bubblesUsed)
    sink.double(l + "time", level.totalTime)
    sink.int(l + "tot", level.totalCollectibles)
    sink.double(l + "rot", level.pictureRotation)
    sink.int(l + "mode", level.gameMode.number)
    sink.text(l + "cap", level.captured.mkString(","))
    for (score, i) <- level.scores.zipWithIndex do
      sink.int(s"${l}s$i.bb", score.bestBubblesUsed)
      sink.int(s"${l}s$i.bc", score.bestCollectiblesCaptured)
      sink.double(s"${l}s$i.bt", score.bestTime)
      sink.int(s"${l}s$i.hs", score.highScore)
