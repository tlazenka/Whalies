package whaley.machine

/** A state machine, written down as a table: what can happen in which state, and which state comes of it.
  *
  * The table is a partial function, so its lines are ordinary cases that can look into what a state and an event hold. What
  * has no line cannot happen. Should it happen all the same, the program has a mistake, and `next` says so.
  */
trait Machine[State, Event]:
  /** For people. */
  def name: String
  def table: PartialFunction[(State, Event), State]

  final def allows(state: State, event: Event): Boolean = table.isDefinedAt((state, event))

  final def next(state: State, event: Event): State =
    if allows(state, event) then table((state, event))
    else throw IllegalStateException(s"$name: $event cannot happen in $state")

object Machine:
  /** What a state or an event is called, without what it holds: "Rising" for Rising(Leap(101.0,1.0),3). */
  def nameOf(thing: Any): String = thing.toString.takeWhile(_ != '(')

/** Takes machines from state to state, and tells whoever wants to know. All machines of a game share one. */
trait Journal:
  def note(machine: String, from: Any, event: Any, to: Any): Unit

  final def next[State, Event](machine: Machine[State, Event], state: State, event: Event): State =
    val after = machine.next(state, event)
    note(machine.name, state, event, after)
    after

object Journal:
  /** Nobody wants to know. */
  object Blank extends Journal:
    override def note(machine: String, from: Any, event: Any, to: Any): Unit = ()
