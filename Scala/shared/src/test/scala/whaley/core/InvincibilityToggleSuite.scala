package whaley.core

import whaley.cocos.*

class InvincibilityToggleSuite extends munit.FunSuite:
  private val phone = Size(320.0, 568.0)
  private val desktop = Size(1280.0, 720.0)

  test("the star stays in the corner of the window, beside the game"):
    val corner = Point(1250.0, 690.0)
    val view = Viewport(desktop, phone)
    assert(!view.isInside(view.toGame(corner)))
    assert(InvincibilityToggle.isAt(corner, desktop))
    assert(InvincibilityToggle.isAt(Point(290.0, 538.0), phone))
    assert(!InvincibilityToggle.isAt(Point(290.0, 538.0), desktop))

  test("a press beside the star is not on it"):
    assert(InvincibilityToggle.isAt(Point(268.0, 516.0), phone))
    assert(InvincibilityToggle.isAt(Point(311.0, 559.0), phone))
    for beside <- Vector(Point(267.0, 538.0), Point(312.0, 538.0), Point(290.0, 515.0), Point(290.0, 560.0)) do
      assert(!InvincibilityToggle.isAt(beside, phone), beside.toString)

  test("a window without a size has no star"):
    assert(!InvincibilityToggle.isAt(Point(0.0, 0.0), Size(0.0, 0.0)))
