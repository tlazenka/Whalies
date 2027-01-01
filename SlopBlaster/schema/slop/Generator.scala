package slop

import java.nio.charset.StandardCharsets
import java.nio.file.{Files, Path}

/** What "make gen" runs: it checks the worlds, and writes the SQL and the C of each into gen, beside where it is written
  * down. If it has boxes its Idris goes into idris/NAME: its boxes and its rules about hits, and what those come to when
  * the game runs.
  */
object Generator:

  /** `check`, or `write DIRECTORY` with the directory that has games/ in it. What it returns is how the program ends: 0
    * if all is well.
    */
  def run(worlds: List[World], args: List[String]): Int =
    val wrong = worlds.flatMap(world => Check.of(world))
    if wrong.nonEmpty then
      wrong.foreach(line => System.err.println(line))
      1
    else
      args match
        case List("check") =>
          println("All is well with " + worlds.map(world => world.title).mkString(", ") + ".")
          0
        case List("write", root) =>
          var written = 0
          for world <- worlds do
            val folder = Path.of(root, world.source).resolveSibling("gen")
            Files.createDirectories(folder)
            written += write(folder.resolve(world.id + ".sql"), Write.sqlFile(world))
            written += write(folder.resolve(world.id + ".h"), Write.header(world))
            written += write(folder.resolve(world.id + ".c"), Write.source(world))
            // Its Idris is two modules of the package in idris/, so each goes where a module of that name has to be.
            val modules =
              if Boxes.of(world).isEmpty then Nil
              else List((Write.idrisModule(world), Write.idris(world)), (Write.idrisMeetingsModule(world), Write.idrisMeetings(world)))
            for (name, text) <- modules do
              val module = name.split("\\.").toList
              val file = Path.of(root, ("idris" :: module.init)*).resolve(module.last + ".idr")
              Files.createDirectories(file.getParent)
              written += write(file, text)
          if written == 0 then println("Nothing has changed.")
          0
        case _ =>
          System.err.println("usage: check | write DIRECTORY")
          2

  /** A file is only written if it is to say something else than it does, so that nothing is built again for nothing. */
  private def write(path: Path, text: String): Int =
    val bytes = text.getBytes(StandardCharsets.UTF_8)
    if Files.exists(path) && java.util.Arrays.equals(Files.readAllBytes(path), bytes) then 0
    else
      Files.write(path, bytes)
      println("wrote " + path.toString)
      1
