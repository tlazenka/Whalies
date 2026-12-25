package whaley.core

import whaley.cocos.*

/** Constants.m */
object Palette:
  val Red: Color = Color(255, 44, 56)
  val Purple: Color = Color(153, 153, 255)
  val Magenta: Color = Color(211, 24, 149)
  val Gray: Color = Color(166, 166, 166)
  val Burnt: Color = Color(255, 0, 0)

/** Player.m: the picture of a whale. It is another one when the game is finished. The player's own has a role, as today's look
  * gives it faces.
  */
final class WhaleSprite(director: Director, isFinished: Boolean, isPlayer: Boolean = false) extends Sprite(director):
  private val frames =
    if isFinished then Vector(GameData.PlayerWin1, GameData.PlayerWin2, GameData.PlayerWin3)
    else Vector(GameData.Player1, GameData.Player2, GameData.Player3)

  show(frames(0))
  anchor = Point.Zero
  run(Change.Animate(frames).over((3.0f * 0.25f).toDouble).forever)

  override protected[whaley] def draw(list: DrawList, transform: Transform): Unit =
    if isPlayer then role = frame.map(shown => Part.OfWhale(frames.indexOf(shown)))
    super.draw(list, transform)

/** Collectible.m: a coin. */
class CoinSprite(director: Director) extends Sprite(director):
  private val frames = Vector(GameData.Coin1, GameData.Coin2, GameData.Coin3, GameData.Coin4, GameData.Coin5, GameData.Coin6,
    GameData.Coin7, GameData.Coin8)

  show(frames(0))
  run(Change.Animate(frames).over((8.0f * 0.1f).toDouble).forever)

/** One that can be taken. Coins are known by their place on the map's list. */
final class Coin(director: Director, val number: Int) extends CoinSprite(director):
  def circle: Circle = Helpers.circle(this)
