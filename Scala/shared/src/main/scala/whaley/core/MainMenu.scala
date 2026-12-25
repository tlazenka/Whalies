package whaley.core

import whaley.cocos.*
import whaley.machine.Machine

/** What a finger does to the pictures on the menu's wall. */
enum Gesture:
  case Idle
  /** It rests on a level's picture. That opens if it stays for a second. */
  case Pressing(level: Int, touch: Touch)
  /** It has moved off the picture, and may come back. */
  case Strayed(level: Int)
  /** The picture is open. */
  case Looking(painting: Sprite)

enum GestureEvent:
  /** On a picture, or beside them all. */
  case PressedPicture(level: Int, touch: Touch)
  case PressedWall
  /** Still, or again. */
  case MovedOnPicture(touch: Touch)
  case MovedOff
  case Opened(painting: Sprite)
  case Lifted
  /** On the open picture. */
  case PressedPainting

object GestureMachine extends Machine[Gesture, GestureEvent]:
  import Gesture.*, GestureEvent.*

  override val name: String = "Gesture"

  // A finger that the system takes away is not heard of again, so one may come down where another still seems to be.
  override val table: PartialFunction[(Gesture, GestureEvent), Gesture] =
    case (Idle | Pressing(_, _) | Strayed(_), PressedPicture(level, touch)) => Pressing(level, touch)
    case (Idle | Pressing(_, _) | Strayed(_), PressedWall) => Idle
    case (Looking(_), PressedPainting) => Idle

    case (Pressing(level, _), MovedOnPicture(touch)) => Pressing(level, touch)
    case (Strayed(level), MovedOnPicture(touch)) => Pressing(level, touch)
    case (Pressing(level, _), MovedOff) => Strayed(level)
    case (Strayed(level), MovedOff) => Strayed(level)

    case (Pressing(_, _), Opened(painting)) => Looking(painting)
    case (Looking(painting), Lifted) => Looking(painting)
    case (Idle | Pressing(_, _) | Strayed(_), Lifted) => Idle

/** MainMenu.m: the title, whose letters turn to dust when touched; a framed picture for each level, which swings when
  * the wall is knocked on, opens when held and starts its level when tapped; and the bubble of the extra bounce.
  */
final class MainMenu(app: WhaleyApp) extends Scene(app.director):
  import Gesture.*, GestureEvent.*

  private var now: Gesture = Idle
  /** It runs while a finger rests on a picture, and only then. */
  private var opening: Option[Timer] = None
  private val knockSound = app.soundSource(Sound.Knock)

  knockSound.setGain(0.5f)
  app.emit(Event.MusicResume)
  isTouchEnabled = true

  val hasWonGame: Boolean = app.state.isFinished
  addBackground()
  val title: Label = addTitle()
  val pictures: Vector[Node] = addPictures()
  /** Only in a finished game. */
  val titleBubble: Option[Sprite] = if hasWonGame then Some(addTitleBubble()) else None
  val extraBounceBubble: Sprite = addExtraBounceBubble()

  def gesture: Gesture = now

  /** The image for the shorter screen is on the app's list of files, but there is none. */
  private def addBackground(): Unit =
    if app.isTall then
      val background = Sprite(director)
      background.show(GameData.MenuBack.whole)
      background.anchor = Point.Zero
      add(background)
    else add(MissingSprite(director))

  private def addTitle(): Label =
    val title = if hasWonGame then Label(director, GameData.TitleFont2, "Glad Whale") else Label(director, GameData.TitleFont, "Gray Whale")
    // By hand, because of the ligatures.
    title.anchor = Point.Zero
    title.position = Point(24.0, size.height - title.size.height - 20.0)
    title.opacity = 0
    add(title)
    for i <- 0 until title.children.length; letter <- title.childByTag(i) do
      letter.run((if app.state.poppedLetters(i) then Change.FadeTo(MainMenu.Dusty) else Change.FadeIn).over(MainMenu.Tenth))
    title

  /** Two rows of three. */
  private def addPictures(): Vector[Node] =
    val pictures = app.state.levels.take(GameState.NumLevels).map(level => newPicture(level))
    val width = pictures(0).scaledWidth + 20.0
    val height = pictures(0).scaledHeight + 15.0
    val left = (size.width - width * 3.0) / 2.0 + 10.0
    var x = left
    var y = title.position.y
    for (picture, i) <- pictures.zipWithIndex do
      if i % 3 == 0 then
        x = left
        y -= height
      picture.position = Point(x, y)
      x += width
      add(picture)
    pictures

  /** A frame, with a painting in it if the player has got that far. */
  private def newPicture(level: Level): Node =
    val picture = Node(director)
    val frame = Sprite(director)
    frame.show(GameData.Frame.whole)
    frame.anchor = Point.Zero
    picture.size = frame.size
    picture.rotation = level.pictureRotation.toFloat
    if isOpen(level.number) then
      val painting = Sprite(director)
      painting.show(GameData.painting(level.number, false).whole)
      painting.scaleX = (320.0 / 1.6 / painting.size.width).toFloat
      painting.scaleY = (480.0 / 1.6 / painting.size.height).toFloat
      painting.position = Point(frame.size.width / 2.0, frame.size.height / 2.0)
      picture.add(painting)
    picture.add(frame)
    picture.scale = 0.2f
    val shade = LayerColor(director, Color.Black, 100, picture.size)
    shade.tag = MainMenu.ShadeTag
    shade.isVisible = false
    picture.add(shade)
    picture

  private def isOpen(level: Int): Boolean = level <= app.state.levelsAchieved

  private def addTitleBubble(): Sprite =
    val bubble = Sprite(director)
    bubble.role = Some(Part.TitleBubble)
    bubble.show(GameData.Bubble.whole)
    bubble.scale = 0.0625f
    bubble.position = Point(title.position.x + title.size.width + 14.0, title.position.y + 52.0)
    add(bubble)
    bubble

  private def addExtraBounceBubble(): Sprite =
    val bubble = Sprite(director)
    bubble.show(GameData.Bubble.whole)
    bubble.color = Palette.Magenta
    bubble.scale = 0.125f
    bubble.opacity = 150
    bubble.isVisible = app.state.hasExtraBounce
    bubble.position = Point(size.width / 2.0 - 19.0, title.position.y + 65.0)
    add(bubble)
    bubble

  override def gone(): Unit =
    knockSound.stop()
    knockSound.free()

  // ---- the pictures ----

  /** The level whose picture is there, if the player has got that far. */
  private def levelAt(at: Point): Option[Int] =
    pictures.indices.find(i => isOpen(i + 1) && Helpers.bounds(pictures(i)).contains(at)).map(i => i + 1)

  private def shade(picture: Node): Option[Node] = picture.childByTag(MainMenu.ShadeTag)
  private def clearShades(): Unit = pictures.foreach(picture => shade(picture).foreach(shade => shade.isVisible = false))

  private def happen(event: GestureEvent): Unit =
    now = app.journal.next(GestureMachine, now, event)
    now match
      case Pressing(level, _) =>
        shade(pictures(level - 1)).foreach(shade => shade.isVisible = true)
        if opening.isEmpty then opening = Some(every(1.0)(_ => open()))
      case _ => stopOpening()

  private def stopOpening(): Unit =
    opening.foreach(timer => stop(timer))
    opening = None

  /** The finger has rested on a picture for a second. */
  private def open(): Unit = now match
    case Pressing(level, touch) if levelAt(placeOf(touch)).contains(level) =>
      val painting = Sprite(director)
      painting.show(GameData.painting(level, app.isTall).whole)
      painting.position = Point(size.width / 2.0, size.height / 2.0)
      painting.run(Change.FadeIn.over(MainMenu.Tenth))
      painting.opacity = 0
      add(painting)
      happen(Opened(painting))
    case _ => happen(MovedOff)

  // ---- touches ----

  override def touchBegan(touch: Touch): Boolean = now match
    case Looking(painting) =>
      painting.run(Change.FadeOut.over(MainMenu.Tenth))
      clearShades()
      happen(PressedPainting)
      false
    case _ =>
      stopOpening() // the second begins anew
      val at = placeOf(touch)
      levelAt(at) match
        case Some(level) => happen(PressedPicture(level, touch))
        case None =>
          happen(PressedWall)
          if extraBounceBubble.isVisible && Helpers.touch(at, Helpers.circle(extraBounceBubble), radius = 20) then popExtraBounce()
          else knock(at)
      app.save()
      true

  override def touchMoved(touch: Touch): Unit = now match
    case Pressing(level, _) => moveOver(level, touch)
    case Strayed(level) => moveOver(level, touch)
    case Idle | Looking(_) => ()

  private def moveOver(level: Int, touch: Touch): Unit =
    if levelAt(placeOf(touch)).contains(level) then happen(MovedOnPicture(touch))
    else
      happen(MovedOff)
      clearShades()

  override def touchEnded(touch: Touch): Unit =
    val before = now
    happen(Lifted)
    before match
      case Pressing(level, _) => app.changeScene(app.levelScene(app.state.levels(level - 1), app.state.gameMode))
      case Strayed(_) | Idle => clearShades()
      case Looking(_) => ()

  private def popExtraBounce(): Unit =
    extraBounceBubble.isVisible = false
    app.state.hasExtraBounce = false
    app.save()

  /** On the wall: crooked pictures swing back and straight ones swing somewhere. */
  private def knock(at: Point): Unit =
    knockSound.play()
    for (picture, level) <- pictures.zip(app.state.levels) do
      val angle = if picture.rotationX != 0.0f then -picture.rotationX.toDouble else GameState.randomPictureAngle(director.random)
      level.pictureRotation = picture.rotationX + angle
      picture.run(Change.RotateBy(angle.toFloat).over(MainMenu.Tenth))
    popLetters(at)
    val areAllStraight = app.state.levels.take(pictures.length).forall(level => math.abs(level.pictureRotation) <= 0.5)
    if areAllStraight && !hasWonGame then
      app.state.hasExtraBounce = true
      extraBounceBubble.isVisible = true

  private def popLetters(at: Point): Unit =
    val finger = Rect(at.x, at.y, 1.0, 1.0)
    for i <- 0 until title.children.length; letter <- title.childByTag(i) do
      val space = Rect(letter.position.x - letter.size.width / 2.0 + title.position.x,
        letter.position.y - letter.size.height / 2.0 + title.position.y, letter.size.width, letter.size.height)
      if finger.intersects(space) && letter.opacity == 255 then
        app.state.poppedLetters(i) = true
        letter.run(Change.FadeTo(MainMenu.Dusty).over(MainMenu.Tenth))
        val dust = ParticleSpray(director, MainMenu.Dust)
        dust.position = at
        add(dust, z = 10)

object MainMenu:
  private val ShadeTag = 3334
  /** How much is left of a letter that has turned to dust. */
  private val Dusty = 100
  private val Tenth = 0.1f.toDouble

  /** ParticleDust.m */
  private val Dust = Spray(GameData.Dust, count = 250, duration = 0.1f, life = 0.1f, lifeVariance = 0.1f, speed = 70.0f, speedVariance = 40.0f,
    startSize = 5.0f, startSizeVariance = 1.0f, endSize = 7.0f)
