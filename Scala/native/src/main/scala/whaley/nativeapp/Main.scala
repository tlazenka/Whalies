package whaley.nativeapp

import java.io.File
import s2d.backend.gl.GL.glGetError
import s2d.backend.sdl2.SDL.{SDL_CaptureMouse, SDL_Quit}
import s2d.backend.sdl2.Extras.{SDL_FALSE, SDL_TRUE}
import s2d.core.{Drawing, Input, Timing, Window}
import s2d.shapes.{BasicRenderer, Basics}
import s2d.textures.TextureRenderer
import s2d.types.{Color as Paint, Key, MouseButton, Rectangle, Vector2}
import whaley.cocos.*
import whaley.core.*
import whaley.machine.Journal

/** The game in a window: GameHost, with what SDL and OpenGL have for a clock, a finger, a picture and sound. */
object Main:
  def main(args: Array[String]): Unit =
    val options = Options.parse(args)
    options.errand match
      case Errand.Help => println(Options.usage)
      case Errand.Headless(refreshes) => playTwice(options, refreshes)
      case Errand.Play | Errand.Smoke(_) => DesktopGame.run(options)

  /** The same touches at the same refreshes make the same game. */
  private def playTwice(options: Options, refreshes: Int): Unit =
    val first = play(options, refreshes)
    if play(options, refreshes) != first then throw IllegalStateException("The same input made another game")
    println(s"HEADLESS OK steps=$refreshes $first")

  private def play(options: Options, refreshes: Int): String =
    val host = GameHost(Silence, MemoryStorage(), options.level.orElse(Some(1)))
    for i <- 0 until refreshes do
      Demonstration.beforeFrame(host, i)
      host.advance(1.0 / 60.0)
    Demonstration.report(host)

/** A bubble under the whale now and then, and a pause: for runs without a player. */
private object Demonstration:
  def beforeFrame(host: GameHost, frame: Int): Unit =
    for game <- host.game.levelsOnScreen.headOption do
      val whale = game.convertToWorldSpace(game.whale.middle)
      if frame % 45 == 20 then host.pointerDown(Point(whale.x, host.game.director.winSize.height - whale.y + 40.0))
      else if frame % 45 == 21 then host.pointerUp()
      else if frame == 70 || frame == 85 then host.togglePause()

  def report(host: GameHost): String =
    val frames = s"frames=${host.game.director.frameCount}"
    host.game.levelsOnScreen.headOption match
      case None => s"$frames menu"
      case Some(game) =>
        val at = game.whale.at
        s"$frames level=${game.level.number} x=${at.x} y=${at.y} coins=${game.level.captured.length} bubbles=${game.level.bubblesUsed}"

private object DesktopGame:
  private val Keys: Vector[(Key, Command)] = Vector(
    Key.F1 -> Command.ToggleInvincibility, Key.I -> Command.ToggleInvincibility, Key.Space -> Command.TogglePause, Key.M -> Command.Quit,
    Key.Escape -> Command.Quit, Key.R -> Command.StartOver, Key.N -> Command.OpenNext, Key.Enter -> Command.OpenLatest,
    Key.One -> Command.Open(1), Key.Two -> Command.Open(2), Key.Three -> Command.Open(3), Key.Four -> Command.Open(4),
    Key.Five -> Command.Open(5), Key.Six -> Command.Open(6))

  private val Help = """Menu: click a painting to play; hold it to see it, then click to close. Enter: the latest level.
    |Level: click to shoot bubbles; drag them. Top bar / Space: pause. M/Esc: quit. R: restart. N: next level.
    |1-6: a level. Star / F1 / I: invincibility. Esc in the menu: end. The game is saved.""".stripMargin

  def run(options: Options): Unit =
    val directory = Assets.find(options.assets)
    try
      openWindow(options)
      runInWindow(options, directory)
    finally
      if Window.isReady then
        SDL_CaptureMouse(SDL_FALSE)
        TextureRenderer.cleanup()
        BasicRenderer.cleanup()
        Window.close()
      SDL_Quit()

  private def openWindow(options: Options): Unit =
    Window.create(options.width, options.height, GameInfo.name)
    Input.setExitKey(Key.Unknown)
    Timing.setTargetFPS(if options.errand == Errand.Play then 60 else 0)
    while glGetError().toInt != 0 do ()
    if !BasicRenderer.initialize() then throw IllegalStateException("S2D could not initialize its shape renderer")
    if !TextureRenderer.initialize() then throw IllegalStateException("S2D could not initialize its texture renderer")

  private def runInWindow(options: Options, directory: File): Unit =
    // Nothing without a sound device.
    val audio = NativeAudio.open(directory)
    val view = if options.showsStates then Some(StateView()) else None
    try
      val host = options.errand match
        case Errand.Smoke(_) => hostOf(audio, MemoryStorage(), options.level.orElse(Some(1)), view)
        case _ => hostOf(audio, FileStorage(), options.level, view)
      host.hasOriginalLook = options.isOriginalLook
      host.setMotionReduced(options.isMotionReduced)
      val size = host.game.director.winSize
      val surface = S2DSurface(size.width.toInt, size.height.toInt, directory)
      try
        checkGraphics("loading the game's images")
        val game = DesktopGame(host, surface, Painter(size.width.toInt, size.height.toInt), view)
        options.errand match
          case Errand.Smoke(frames) => game.demonstrate(frames)
          case _ =>
            println(s"Whaley: Scala Native / S2D. Assets: ${directory.getAbsolutePath}")
            println(Help)
            game.play()
      finally surface.close()
    finally audio.foreach(sound => sound.close())

  private def hostOf(audio: Option[SoundPlayer], storage: GameStorage, level: Option[Int], view: Option[StateView]): GameHost =
    GameHost(audio.getOrElse(Silence), storage, level, view.getOrElse(Journal.Blank))

  def checkGraphics(stage: String): Unit =
    val error = glGetError().toInt
    if error != 0 then throw IllegalStateException(s"OpenGL error $error while $stage")

/** The left button of the mouse, as the finger. */
private enum Mouse:
  case Up
  /** It is on the game, and was last seen there. */
  case Down(at: Point)

private final class DesktopGame(host: GameHost, surface: S2DSurface, painter: Painter, view: Option[StateView]):
  private var mouse: Mouse = Mouse.Up
  private var title = GameInfo.name

  def play(): Unit =
    var isOver = false
    while !isOver && Window.isOpen() do
      Drawing.beginFrame()
      watchWindow()
      isOver = readKeys()
      readMouse()
      host.advance(Timing.delta)
      draw()
      drawStar()
      Drawing.endFrame()
      tellStates()
    // The game is saved.
    host.setHidden(true)

  def demonstrate(frames: Int): Unit =
    for frame <- 0 until frames do
      if !Window.isOpen() then throw IllegalStateException(s"The window closed after $frame frames")
      Drawing.beginFrame()
      Demonstration.beforeFrame(host, frame)
      host.advance(1.0 / 60.0)
      draw()
      Drawing.endFrame()
      tellStates()
      DesktopGame.checkGraphics(s"drawing frame $frame")
    println(s"SMOKE OK ${Demonstration.report(host)}")

  /** --states */
  private def tellStates(): Unit = view.foreach(view => view.news().foreach(step => println(step)))

  // ---- drawing ----

  private def window: Size = Size(Window.width.toDouble, Window.height.toDouble)
  private def viewport: Viewport = Viewport(window, host.game.director.winSize)

  private def draw(): Unit =
    if host.isDue then surface.paint(host.draws(), painter)
    Drawing.clear(Paint(0, 0, 0))
    surface.show(viewport)
    if title != host.title then
      title = host.title
      Window.setTitle(title)

  private def drawStar(): Unit =
    val bounds = InvincibilityToggle.bounds(window)
    val button = Rectangle(bounds.x.toFloat, bounds.y.toFloat, bounds.width.toFloat, bounds.height.toFloat)
    val isOn = host.isInvincible
    val color = if isOn then Paint(255, 210, 74) else Paint(255, 255, 255)
    Basics.rectangleRounded(button, 0.36f, 6, if isOn then Paint(43, 36, 10, 230) else Paint(0, 0, 0, 204))
    Basics.rectangleRoundedOutline(button, 0.36f, 6, if isOn then color else Paint(102, 102, 102))
    val center = Vector2((bounds.x + bounds.width / 2.0).toFloat, (bounds.y + bounds.height / 2.0).toFloat)
    val inset = (InvincibilityToggle.Side - InvincibilityToggle.IconSide) / 2.0
    val corners = InvincibilityToggle.Star.map(point => Vector2((bounds.x + inset + point.x).toFloat, (bounds.y + inset + point.y).toFloat))
    for (start, end) <- corners.zip(corners.drop(1) :+ corners.head) do
      if isOn then Basics.triangle(center, start, end, color)
      Basics.lineThick(start, end, 1.8f, color)
    BasicRenderer.flush()

  // ---- the window, the keys and the mouse ----

  private def watchWindow(): Unit =
    val isAway = Window.isMinimized || Window.isHidden
    host.setHidden(isAway)
    if !isAway then
      // It may have gone and come back between two frames.
      if Window.didLoseFocus then host.setActive(false)
      host.setActive(Window.isFocused)
    if Window.didLoseFocus || !Window.isFocused then letGo()

  /** Whether the program is to end. */
  private def readKeys(): Boolean =
    val hasModifier = Vector(Key.LeftControl, Key.RightControl, Key.LeftAlt, Key.RightAlt).exists(key => Input.isKeyDown(key))
    val isEnd = !hasModifier && !host.isInLevel && Input.isKeyPressed(Key.Escape)
    if !hasModifier then for (key, command) <- DesktopGame.Keys if Input.isKeyPressed(key) do host.obey(command)
    isEnd

  private def letGo(): Unit =
    mouse = Mouse.Up
    SDL_CaptureMouse(SDL_FALSE)

  private def readMouse(): Unit =
    val at = Point(Input.getMouseX().toDouble, Input.getMouseY().toDouble)
    val inGame = viewport.toGame(at)
    mouse match
      case Mouse.Up if Input.isMouseButtonPressed(MouseButton.Left) =>
        if InvincibilityToggle.isAt(at, window) then host.toggleInvincibility()
        else if viewport.isInside(inGame) then
          mouse = Mouse.Down(at)
          SDL_CaptureMouse(SDL_TRUE)
          host.pointerDown(inGame)
      case Mouse.Down(before) if before != at =>
        mouse = Mouse.Down(at)
        host.pointerMoved(inGame)
      case _ => ()
    if mouse != Mouse.Up && !Input.isMouseButtonDown(MouseButton.Left) then
      letGo()
      host.pointerUp()
