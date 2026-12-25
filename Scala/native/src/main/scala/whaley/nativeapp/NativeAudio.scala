package whaley.nativeapp

import java.io.File
import scala.collection.mutable.HashMap
import scala.scalanative.unsafe.*
import whaley.core.*

/** whaley_audio.c, over SDL_mixer. */
@extern
private object AudioBridge:
  def whaley_audio_open(effects: CInt): Ptr[Byte] = extern
  def whaley_audio_close(audio: Ptr[Byte]): Unit = extern
  def whaley_audio_error(): CString = extern
  def whaley_audio_load(audio: Ptr[Byte], effect: CInt, path: CString): CInt = extern
  def whaley_audio_play(audio: Ptr[Byte], effect: CInt, volume: CInt): CInt = extern
  def whaley_audio_is_playing(audio: Ptr[Byte], voice: CInt): CInt = extern
  def whaley_audio_stop(audio: Ptr[Byte], voice: CInt): Unit = extern
  def whaley_audio_music(audio: Ptr[Byte], path: CString): CInt = extern
  def whaley_audio_music_playing(audio: Ptr[Byte], playing: CInt): Unit = extern
  def whaley_audio_suspend(audio: Ptr[Byte], suspended: CInt): Unit = extern

/** One of the game's sources of sound. */
private final class Voice(val effect: Int):
  var volume: Int = 128
  /** What it was last given to play: a number of whaley_audio_play's, which knows whether that is over. */
  var played: Option[Int] = None

private object NativeAudio:
  /** Nothing if there is no sound device. */
  def open(directory: File): Option[NativeAudio] =
    val handle = AudioBridge.whaley_audio_open(Sound.Effects.length)
    if handle == null then
      complain()
      None
    else
      for (effect, i) <- Sound.Effects.zipWithIndex do
        val path = File(directory, effect.file).getAbsolutePath
        val result = Zone.acquire { implicit zone => AudioBridge.whaley_audio_load(handle, i, toCString(path)) }
        if result != 0 then complain()
      Some(NativeAudio(directory, handle))

  private[nativeapp] def complain(): Unit =
    val error = AudioBridge.whaley_audio_error()
    System.err.println("Whaley audio: " + (if error == null then "unknown SDL_mixer error" else fromCString(error)))

/** Belongs to the main thread. SDL's mixing thread never calls into Scala. */
private final class NativeAudio(directory: File, handle: Ptr[Byte]) extends SoundPlayer:
  private val voices: HashMap[Int, Voice] = HashMap()

  def close(): Unit = AudioBridge.whaley_audio_close(handle)

  private def isPlaying(voice: Voice): Boolean =
    voice.played.exists(number => AudioBridge.whaley_audio_is_playing(handle, number) != 0)
  private def silence(voice: Voice): Unit = voice.played.foreach(number => AudioBridge.whaley_audio_stop(handle, number))
  private def start(voice: Voice): Unit =
    voice.played = Some(AudioBridge.whaley_audio_play(handle, voice.effect, voice.volume))

  override def newSource(source: Int, sound: Sound): Unit = voices(source) = Voice(Sound.Effects.indexOf(sound))
  override def setGain(source: Int, gain: Float): Unit = voices.get(source).foreach(voice => voice.volume = math.round(gain * 128.0f))
  override def play(source: Int): Unit =
    for voice <- voices.get(source) do
      silence(voice)
      start(voice)
  override def playIfIdle(source: Int): Unit = for voice <- voices.get(source) if !isPlaying(voice) do start(voice)
  override def stop(source: Int): Unit = voices.get(source).foreach(voice => silence(voice))
  override def free(source: Int): Unit = voices.remove(source).foreach(voice => silence(voice))
  override def freeAll(): Unit =
    voices.values.foreach(voice => silence(voice))
    voices.clear()
  override def playEffect(sound: Sound): Unit = AudioBridge.whaley_audio_play(handle, Sound.Effects.indexOf(sound), 128)

  override def startMusic(track: Sound): Unit =
    val path = File(directory, track.file).getAbsolutePath
    val result = Zone.acquire { implicit zone => AudioBridge.whaley_audio_music(handle, toCString(path)) }
    if result != 0 then NativeAudio.complain()
  override def setMusicPlaying(playing: Boolean): Unit = AudioBridge.whaley_audio_music_playing(handle, if playing then 1 else 0)
  override def setSuspended(suspended: Boolean): Unit = AudioBridge.whaley_audio_suspend(handle, if suspended then 1 else 0)
