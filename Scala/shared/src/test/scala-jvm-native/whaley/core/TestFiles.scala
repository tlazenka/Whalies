package whaley.core

import java.nio.charset.StandardCharsets.ISO_8859_1
import java.nio.file.{Files, Paths}

object TestFiles:
  def read(path: String): String = new String(Files.readAllBytes(Paths.get(path)), ISO_8859_1)
