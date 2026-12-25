package whaley.web

import org.scalajs.dom
import scala.collection.mutable.HashMap
import scala.scalajs.concurrent.JSExecutionContext.Implicits.queue
import whaley.core.*

/** Where the sounds go. A browser lets a page make some only once somebody has pressed something. */
private enum Output:
  case Locked
  case Open(context: dom.AudioContext)
  case Missing

/** What one of the game's sources of sound is doing. */
private enum Voicing:
  case Silent
  /** It begins as soon as its sound has arrived. */
  case Waiting
  case Playing(node: dom.AudioBufferSourceNode)

private final class Voice(val sound: Sound):
  var gain: Double = 1.0
  var voicing: Voicing = Voicing.Silent

/** The effects through Web Audio, and the long music through a media element, which streams it. */
private final class WebAudio(folder: String) extends SoundPlayer:
  private var output: Output = Output.Locked
  private var isSuspended = false
  private val buffers: HashMap[Sound, dom.AudioBuffer] = HashMap()
  private val voices: HashMap[Int, Voice] = HashMap()
  /** Sounds without a source get one, with a number of its own below zero. */
  private var effects = 0
  private var music: Option[dom.HTMLAudioElement] = None
  private var isMusicWanted = false

  private def report(problem: String): Unit = dom.console.warn(s"Whaley audio: $problem")

  // ---- the output ----

  /** Somebody has pressed something: for every press and every key. */
  def unlock(): Unit =
    if output == Output.Locked then output = open()
    if !isSuspended then wake()
    // Not a track that has run out: the game says when to start over.
    if music.exists(track => !track.ended) then applyMusic()

  private def open(): Output =
    try
      val context = new dom.AudioContext()
      Sound.Effects.foreach(sound => load(context, sound))
      Output.Open(context)
    catch case error: Throwable =>
      report(s"cannot start: ${error.getMessage}")
      Output.Missing

  private def load(context: dom.AudioContext, sound: Sound): Unit =
    val loaded = dom.fetch(folder + sound.file).toFuture
      .flatMap(response => response.arrayBuffer().toFuture)
      .flatMap(data => context.decodeAudioData(data).toFuture)
    loaded.foreach(buffer => arrived(sound, buffer))
    loaded.failed.foreach(error => report(s"${sound.file}: ${error.getMessage}"))

  private def arrived(sound: Sound, buffer: dom.AudioBuffer): Unit =
    buffers(sound) = buffer
    for voice <- voices.values.toVector if voice.sound == sound && voice.voicing == Voicing.Waiting do start(voice)

  private def wake(): Unit = output match
    case Output.Open(context) if context.state.toString != "running" =>
      context.resume().toFuture.failed.foreach(error => report(s"cannot go on: ${error.getMessage}"))
    case _ => ()

  // ---- voices ----

  /** From the beginning, whatever it is doing. */
  private def start(voice: Voice): Unit =
    silence(voice)
    voice.voicing = output match
      case Output.Open(context) if !isSuspended => buffers.get(voice.sound) match
        case Some(buffer) => Voicing.Playing(play(voice, context, buffer))
        case None => Voicing.Waiting
      case _ => Voicing.Silent

  private def play(voice: Voice, context: dom.AudioContext, buffer: dom.AudioBuffer): dom.AudioBufferSourceNode =
    val node = context.createBufferSource()
    val volume = context.createGain()
    node.buffer = buffer
    volume.gain.value = voice.gain
    node.connect(volume)
    volume.connect(context.destination)
    node.onended = (_: dom.Event) => ended(voice, node)
    node.start(0.0)
    node

  private def silence(voice: Voice): Unit =
    val before = voice.voicing
    voice.voicing = Voicing.Silent
    before match
      case Voicing.Playing(node) => node.stop(0.0)
      case Voicing.Waiting | Voicing.Silent => ()

  /** It has run out, or was stopped, and then the voice may be playing something else by now. */
  private def ended(voice: Voice, node: dom.AudioBufferSourceNode): Unit =
    node.disconnect()
    voice.voicing match
      case Voicing.Playing(current) if current eq node =>
        voice.voicing = Voicing.Silent
        for (source, other) <- voices.toVector if source < 0 && (other eq voice) do voices.remove(source)
      case _ => ()

  override def newSource(source: Int, sound: Sound): Unit = voices(source) = Voice(sound)
  override def setGain(source: Int, gain: Float): Unit = voices.get(source).foreach(voice => voice.gain = gain.toDouble)
  override def play(source: Int): Unit = voices.get(source).foreach(voice => start(voice))
  override def playIfIdle(source: Int): Unit =
    for voice <- voices.get(source) if voice.voicing == Voicing.Silent do start(voice)
  override def stop(source: Int): Unit = voices.get(source).foreach(voice => silence(voice))
  override def free(source: Int): Unit = voices.remove(source).foreach(voice => silence(voice))
  override def freeAll(): Unit =
    voices.values.foreach(voice => silence(voice))
    voices.clear()

  override def playEffect(sound: Sound): Unit =
    effects -= 1
    newSource(effects, sound)
    play(effects)

  // ---- music ----

  override def startMusic(track: Sound): Unit =
    music.foreach(before => before.pause())
    val element = dom.document.createElement("audio").asInstanceOf[dom.HTMLAudioElement]
    element.preload = "metadata"
    element.addEventListener("error", (_: dom.Event) => report(s"${track.file} cannot be played"))
    element.src = folder + track.file
    music = Some(element)
    isMusicWanted = true
    applyMusic()

  override def setMusicPlaying(playing: Boolean): Unit =
    isMusicWanted = playing
    applyMusic()

  /** `play` on a track that has run out starts it over. */
  private def applyMusic(): Unit =
    for element <- music do
      if !isMusicWanted || isSuspended || output == Output.Locked then element.pause()
      else if element.paused then element.play().toOption.foreach(started => started.toFuture.failed.foreach(_ => refused()))

  /** The browser does not let it play yet, or it was paused before it had begun. The next press or the game tries again. */
  private def refused(): Unit = ()

  // ---- the page ----

  override def setSuspended(suspended: Boolean): Unit =
    isSuspended = suspended
    output match
      case Output.Open(context) if suspended =>
        context.suspend().toFuture.failed.foreach(error => report(s"cannot stop: ${error.getMessage}"))
      case _ => if !suspended then wake()
    applyMusic()
