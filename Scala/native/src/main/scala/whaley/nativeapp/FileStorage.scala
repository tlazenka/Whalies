package whaley.nativeapp

import java.io.File
import java.nio.charset.StandardCharsets.UTF_8
import java.nio.file.{Files, StandardCopyOption}
import whaley.core.GameStorage

/** Files in the user's data directory. The game is whaley.sav, in the format of the raylib build. */
private final class FileStorage extends GameStorage:
  private lazy val directory: File =
    val home = File(sys.props.getOrElse("user.home", "."))
    val os = sys.props.getOrElse("os.name", "")
    sys.env.get("WHALEY_SAVE_DIR").filter(path => path.nonEmpty) match
      case Some(path) => File(path)
      case None if os.startsWith("Windows") =>
        File(sys.env.getOrElse("LOCALAPPDATA", File(home, "AppData/Local").getPath), "Whaley")
      case None if os.startsWith("Mac") => File(home, "Library/Application Support/Whaley")
      case None => File(sys.env.getOrElse("XDG_DATA_HOME", File(home, ".local/share").getPath), "whaley")

  private def complain(what: String, error: Throwable): Unit = System.err.println(s"Whaley could not $what: ${error.getMessage}")

  private def read(name: String): Option[String] =
    val file = File(directory, name)
    try
      if file.isFile && file.length() <= 4000000 then Some(new String(Files.readAllBytes(file.toPath), UTF_8)) else None
    catch case error: Throwable =>
      complain(s"read $name", error)
      None

  /** Beside the old file first, and then in its place, so that one of the two is always whole. */
  private def write(name: String, text: String): Unit =
    try
      Files.createDirectories(directory.toPath)
      val temporary = Files.createTempFile(directory.toPath, name, ".new")
      try
        Files.write(temporary, text.getBytes(UTF_8))
        // Scala Native 0.5.12 has same-directory rename/MoveFileExW, but no ATOMIC_MOVE.
        Files.move(temporary, File(directory, name).toPath, StandardCopyOption.REPLACE_EXISTING)
      finally Files.deleteIfExists(temporary)
    catch case error: Throwable => complain(s"save $name", error)

  override def loadGame(): Option[String] = read("whaley.sav")
  override def saveGame(text: String): Unit = write("whaley.sav", text)
  override def loadOldProgress(): Option[String] = read("progress-v1.txt")
  override def loadInvincible(): Boolean = read("invincible.txt").contains("true")
  override def saveInvincible(value: Boolean): Unit = write("invincible.txt", value.toString)
