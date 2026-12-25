package whaley.core

import scala.scalajs.js
import scala.scalajs.js.annotation.JSImport

/** Node's own module */
@js.native
@JSImport("fs", JSImport.Namespace)
private object NodeFiles extends js.Object:
  def readFileSync(path: String, encoding: String): String = js.native

object TestFiles:
  def read(path: String): String = NodeFiles.readFileSync(path, "latin1")
