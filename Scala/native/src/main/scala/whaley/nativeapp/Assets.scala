package whaley.nativeapp

import java.io.File
import scala.scalanative.unsafe.*
import s2d.backend.sdl2.SDL.SDL_free
import whaley.core.{Look, Sound}

@extern
@link("SDL2")
private object ExecutableDirectory:
  def SDL_GetBasePath(): CString = extern

private object Assets:
  private val Needed: Vector[String] =
    Look.images.indices.toVector.filter(index => Look.isShown(index)).map(index => Look.images(index)) ++
      Sound.values.toVector.map(sound => sound.file)

  /** The directory that was named, or the first of the usual ones that has everything. */
  def find(named: Option[File]): File =
    val chosen = named.orElse(sys.env.get("WHALEY_ASSET_ROOT").filter(path => path.nonEmpty).map(path => File(path)))
    val candidates = chosen match
      case Some(directory) => Vector(directory)
      case None => Vector(File("target/assets"), File("Scala/target/assets")) ++ besideExecutable.toVector
    candidates.find(directory => Needed.forall(name => File(directory, name).isFile)) match
      case Some(directory) => directory.getCanonicalFile
      case None => throw IllegalArgumentException(
        "Whaley assets are missing. Generate them with the Scala build, or use --assets DIRECTORY / WHALEY_ASSET_ROOT. " +
          s"Expected ${Needed.mkString(", ")}. Checked: ${candidates.map(directory => directory.getAbsolutePath).mkString(", ")}")

  private def besideExecutable: Option[File] =
    val path = ExecutableDirectory.SDL_GetBasePath()
    if path == null then None
    else
      try Some(File(fromCString(path), "assets"))
      finally SDL_free(path.asInstanceOf[Ptr[Byte]])
