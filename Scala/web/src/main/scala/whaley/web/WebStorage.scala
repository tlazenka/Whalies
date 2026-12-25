package whaley.web

import org.scalajs.dom
import whaley.core.*

/** Keeps things in the page's local storage: the game under the key and in the format of the raylib build's page. A
  * browser may refuse, and then nothing is kept.
  */
private final class WebStorage extends GameStorage:
  private def read(key: String): Option[String] =
    try Option(dom.window.localStorage.getItem(key))
    catch case _: Throwable => None

  private def write(key: String, text: String): Unit =
    try dom.window.localStorage.setItem(key, text)
    catch case error: Throwable => dom.console.warn(s"Whaley cannot save in this browser: ${error.getMessage}")

  override def loadGame(): Option[String] = read("whaley.save")
  override def saveGame(text: String): Unit = write("whaley.save", text)
  override def loadOldProgress(): Option[String] = read("whaley.progress.v1")
  override def loadInvincible(): Boolean = read("whaley.invincible").contains("true")
  override def saveInvincible(value: Boolean): Unit = write("whaley.invincible", value.toString)
