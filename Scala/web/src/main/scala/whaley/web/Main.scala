package whaley.web

import org.scalajs.dom
import org.scalajs.dom.html
import scala.collection.mutable.ArrayBuffer
import scala.scalajs.js
import whaley.cocos.*
import whaley.core.*
import whaley.machine.{Journal, Machine}

/** The game in a browser: GameHost, with what the page has for a clock, a finger, a picture and sound. */
object Main:
  def main(args: Array[String]): Unit =
    dom.document.title = GameInfo.name
    try Page().listen()
    catch case error: Throwable => Page.showError(error.getMessage)

/** How far the page has got. */
private enum Life:
  /** So many images are still on their way. */
  case Loading(images: Int)
  case Playing
  /** Something is missing without which there is no game. The page says so, and that is all. */
  case Failed

private enum LifeEvent:
  case ImageArrived, Broke

private object LifeMachine extends Machine[Life, LifeEvent]:
  import Life.*, LifeEvent.*

  override val name: String = "Page"

  override val table: PartialFunction[(Life, LifeEvent), Life] =
    case (Loading(1), ImageArrived) => Playing
    case (Loading(images), ImageArrived) => Loading(images - 1)
    case (_, Broke) => Failed
    case (Failed, ImageArrived) => Failed

private object Page:
  def element(id: String): html.Element =
    val found = dom.document.getElementById(id)
    if found == null then throw IllegalStateException(s"Missing page element: $id")
    found.asInstanceOf[html.Element]

  def showError(problem: String): Unit =
    element("loading").setAttribute("hidden", "")
    element("error").removeAttribute("hidden")
    element("error").textContent = s"Whaley cannot go on. $problem"
    dom.console.error(s"Whaley: $problem")

/** The page of server/app/views/index.scala.html: a canvas, a star beside it, and a line for screen readers.
  *
  * In the address, `?look=2010` is for what the original drew, and `?states` for a look at the game's state machines.
  */
private final class Page:
  private val query = dom.window.location.search
  private val canvas = Page.element("game").asInstanceOf[html.Canvas]
  private val star = Page.element("invincibility").asInstanceOf[html.Button]
  private val status = Page.element("status")
  private val screen = Canvases.pen(canvas)
  private val reducedMotion = dom.window.matchMedia("(prefers-reduced-motion: reduce)")

  private val states: Option[StatePanel] = if query.contains("states") then Some(StatePanel()) else None
  private val journal: Journal = states.map(panel => panel.view).getOrElse(Journal.Blank)
  private val audio = WebAudio("assets/")
  private val host = GameHost(audio, WebStorage(), journal = journal)
  host.hasOriginalLook = query.contains("look=2010")

  private var life: Life = Life.Loading(Look.images.indices.count(index => Look.isShown(index)))
  private var lastFrame: Option[Double] = None
  /** The pointer that is the finger. */
  private var finger: Option[Double] = None

  // The game is painted at its own size, like the original, and that picture is scaled to the page.
  private val game = host.game.director.winSize
  private val picture = Canvases.create(game.width.toInt, game.height.toInt)
  private val surface = CanvasSurface(picture, Look.images.indices.toVector.map(index => image(index)))
  private val painter = Painter(picture.width, picture.height)

  Page.element("invincibility-star").setAttribute("points", InvincibilityToggle.Star.map(point => s"${point.x},${point.y}").mkString(" "))

  // ---- beginning, and going wrong ----

  private def image(index: Int): html.Image =
    val made = dom.document.createElement("img").asInstanceOf[html.Image]
    if Look.isShown(index) then
      val address = s"assets/${Look.images(index)}"
      made.addEventListener("load", (_: dom.Event) => arrived())
      made.addEventListener("error", (_: dom.Event) => fail(s"$address cannot be loaded."))
      made.src = address
    made

  private def arrived(): Unit =
    val wasLoading = life != Life.Failed
    life = journal.next(LifeMachine, life, LifeEvent.ImageArrived)
    if wasLoading && life == Life.Playing then
      Page.element("loading").setAttribute("hidden", "")
      star.disabled = false
      if dom.document.hidden then host.setHidden(true)
      nextFrame()

  private def fail(problem: String): Unit =
    life = journal.next(LifeMachine, life, LifeEvent.Broke)
    star.disabled = true
    audio.setSuspended(true)
    Page.showError(problem)

  // ---- frames ----

  private def nextFrame(): Unit = dom.window.requestAnimationFrame((now: Double) => frame(now))

  private def frame(now: Double): Unit =
    try
      host.setMotionReduced(reducedMotion.matches)
      host.advance(lastFrame.fold(0.0)(last => (now - last) / 1000.0))
      lastFrame = Some(now)
      if host.isDue then
        surface.clear()
        painter.paint(host.draws(), surface)
      present()
      describe()
      states.foreach(panel => panel.show(host.game))
      if life == Life.Playing then nextFrame()
    catch case error: Throwable => fail(error.getMessage)

  private def viewport: Viewport = Viewport(Size(canvas.width.toDouble, canvas.height.toDouble), game)

  private def present(): Unit =
    val box = canvas.getBoundingClientRect()
    val density = math.max(1.0, math.min(3.0, dom.window.devicePixelRatio))
    val width = math.max(1, math.floor(box.width * density + 0.5).toInt)
    val height = math.max(1, math.floor(box.height * density + 0.5).toInt)
    if canvas.width != width then canvas.width = width
    if canvas.height != height then canvas.height = height
    val view = viewport
    screen.fillStyle = "#000000"
    screen.fillRect(0.0, 0.0, width.toDouble, height.toDouble)
    screen.imageSmoothingEnabled = true
    screen.drawImage(picture, view.left, view.top, game.width * view.scale, game.height * view.scale)

  // ---- input ----

  def listen(): Unit =
    canvas.addEventListener("pointerdown", (event: dom.Event) => pointerDown(event.asInstanceOf[dom.PointerEvent]))
    canvas.addEventListener("pointermove", (event: dom.Event) => pointerMoved(event.asInstanceOf[dom.PointerEvent]))
    canvas.addEventListener("pointerup", (event: dom.Event) => pointerUp(event.asInstanceOf[dom.PointerEvent]))
    canvas.addEventListener("pointercancel", (event: dom.Event) => pointerCancelled(event.asInstanceOf[dom.PointerEvent]))
    canvas.addEventListener("lostpointercapture", (event: dom.Event) => pointerCancelled(event.asInstanceOf[dom.PointerEvent]))
    canvas.addEventListener("contextmenu", (event: dom.Event) => event.preventDefault())
    star.addEventListener("click", (_: dom.Event) => starPressed())
    dom.window.addEventListener("keydown", (event: dom.Event) => keyPressed(event.asInstanceOf[dom.KeyboardEvent]))
    dom.window.addEventListener("blur", (_: dom.Event) => host.setActive(false))
    dom.window.addEventListener("focus", (_: dom.Event) => shown())
    dom.window.addEventListener("pagehide", (_: dom.Event) => host.setHidden(true))
    dom.window.addEventListener("pageshow", (_: dom.Event) => shown())
    dom.document.addEventListener("visibilitychange", (_: dom.Event) => if dom.document.hidden then host.setHidden(true) else shown())

  private def shown(): Unit =
    if !dom.document.hidden then
      host.setHidden(false)
      if dom.document.hasFocus() then host.setActive(true)

  private def isFinger(event: dom.PointerEvent): Boolean = finger.contains(event.pointerId.toDouble)

  private def place(event: dom.PointerEvent): Point =
    val box = canvas.getBoundingClientRect()
    viewport.toGame(Point((event.clientX - box.left) * canvas.width / box.width, (event.clientY - box.top) * canvas.height / box.height))

  private def pointerDown(event: dom.PointerEvent): Unit =
    val at = place(event)
    if life == Life.Playing && finger.isEmpty && event.isPrimary && event.button == 0 && viewport.isInside(at) then
      event.preventDefault()
      canvas.focus()
      audio.unlock()
      finger = Some(event.pointerId.toDouble)
      capture(event.pointerId.toDouble)
      host.pointerDown(at)

  /** The canvas goes on hearing of this pointer wherever it is. */
  private def capture(pointer: Double): Unit =
    try canvas.asInstanceOf[js.Dynamic].setPointerCapture(pointer)
    catch case error: Throwable => dom.console.warn(s"Whaley cannot follow the pointer: ${error.getMessage}")

  private def pointerMoved(event: dom.PointerEvent): Unit =
    if isFinger(event) then
      event.preventDefault()
      host.pointerMoved(place(event))

  private def pointerUp(event: dom.PointerEvent): Unit =
    if isFinger(event) then
      event.preventDefault()
      finger = None
      host.pointerUp()

  private def pointerCancelled(event: dom.PointerEvent): Unit =
    if isFinger(event) then
      finger = None
      host.pointerCancelled()

  private def starPressed(): Unit =
    audio.unlock()
    host.toggleInvincibility()

  private def keyPressed(event: dom.KeyboardEvent): Unit =
    if life == Life.Playing && !event.repeat && !event.altKey && !event.ctrlKey && !event.metaKey then
      audio.unlock()
      if commandOf(event.key.toLowerCase).exists(command => host.obey(command)) then event.preventDefault()

  private def commandOf(key: String): Option[Command] = key match
    // They press the star if that has the focus.
    case " " | "enter" if dom.document.activeElement == star => None
    case " " => Some(Command.TogglePause)
    case "enter" => Some(Command.OpenLatest)
    case "m" | "escape" => Some(Command.Quit)
    case "r" => Some(Command.StartOver)
    case "1" | "2" | "3" | "4" | "5" | "6" => Some(Command.Open(key.toInt))
    case "f1" | "i" => Some(Command.ToggleInvincibility)
    case _ => None

  // ---- for those who do not see the picture ----

  private def note(element: html.Element, name: String, value: String): Unit =
    if element.getAttribute(name) != value then element.setAttribute(name, value)

  private def describe(): Unit =
    val invincibility = s"Invincibility ${if host.isInvincible then "on" else "off"}"
    val help = if host.isInLevel then "Space pauses." else "Select a painting, or hold for its preview. Enter opens the latest unlocked level."
    if dom.document.title != host.title then dom.document.title = host.title
    note(canvas, "data-scene", if host.isInLevel then "game" else "gallery")
    note(canvas, "data-paused", host.isPaused.toString)
    note(canvas, "data-invincible", host.isInvincible.toString)
    note(canvas, "aria-label", s"${host.sceneName}. $help F1 or I toggles invincibility.")
    note(star, "aria-checked", host.isInvincible.toString)
    note(star, "title", s"$invincibility (F1 or I)")
    val text = s"${if host.isPaused then "QUIT. CONTINUE." else s"${host.sceneName}."} $invincibility."
    if status.textContent != text then status.textContent = text

/** What `?states` adds to the page: what everything on screen is doing, and the last steps of the state machines. */
private final class StatePanel:
  val view: StateView = StateView()
  private val panel = dom.document.createElement("pre").asInstanceOf[html.Element]
  private val steps: ArrayBuffer[String] = ArrayBuffer()

  panel.id = "states"
  panel.setAttribute("aria-hidden", "true")
  dom.document.body.appendChild(panel)

  def show(game: WhaleyApp): Unit =
    view.news().foreach(step => steps += step)
    if steps.length > StatePanel.Length then steps.remove(0, steps.length - StatePanel.Length)
    val text = (StateView.describe(game) ++ Vector("") ++ steps).mkString("\n")
    if panel.textContent != text then panel.textContent = text

private object StatePanel:
  private val Length = 14
