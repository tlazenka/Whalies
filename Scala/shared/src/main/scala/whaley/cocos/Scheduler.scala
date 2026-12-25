package whaley.cocos

import scala.collection.mutable.{ArrayBuffer, HashMap}

/** Something that goes on over many frames. */
private[cocos] trait Task:
  def step(seconds: Double): Unit
  def isDone: Boolean

/** CCTimer. Its first tick only starts it. */
final class Timer private[cocos] (interval: Double, act: Double => Unit) extends Task:
  private var clock: Clock = Clock.Ready

  override def isDone: Boolean = false

  override def step(seconds: Double): Unit =
    clock = clock match
      case Clock.Ready => Clock.Running(0.0)
      case Clock.Running(before) =>
        val elapsed = before + seconds
        if elapsed >= interval then
          act(elapsed)
          Clock.Running(0.0)
        else Clock.Running(elapsed)

/** The tasks of one node. `next` is the one that comes after the one whose turn it is. */
private final class Agenda(val node: Node):
  val tasks: ArrayBuffer[Task] = ArrayBuffer()
  var next: Int = 0
  /** It has been taken off the list, and is only still there because the list is being gone through. */
  var isOver: Boolean = false

/** The order in which cocos2d serves its nodes, be it with actions or with timers: as they first got one, and each node's in the
  * order in which they were added. Tasks may come and go while others have their turn.
  */
private[cocos] final class Rounds:
  private val list: ArrayBuffer[Agenda] = ArrayBuffer()
  private val byNode: HashMap[Node, Agenda] = HashMap()
  private var current: Option[Agenda] = None

  def add(node: Node, task: Task): Unit =
    if !byNode.contains(node) then
      val fresh = Agenda(node)
      byNode(node) = fresh
      list += fresh
    byNode(node).tasks += task

  def remove(node: Node, task: Task): Unit =
    for agenda <- byNode.get(node) do
      val place = agenda.tasks.indexOf(task)
      if place >= 0 then
        agenda.tasks.remove(place)
        if agenda.next > place then agenda.next -= 1
        closeIfEmpty(agenda)

  def removeAll(node: Node): Unit =
    for agenda <- byNode.get(node) do
      agenda.tasks.clear()
      closeIfEmpty(agenda)

  /** A node that has nothing left to do loses its place, but not before its turn is over. */
  private def closeIfEmpty(agenda: Agenda): Unit =
    if agenda.tasks.isEmpty && !current.contains(agenda) then
      agenda.isOver = true
      byNode.remove(agenda.node)

  def step(seconds: Double): Unit =
    var i = 0
    while i < list.length do
      val agenda = list(i)
      if !agenda.isOver then
        current = Some(agenda)
        if agenda.node.isMoving then serve(agenda, seconds)
        current = None
        closeIfEmpty(agenda)
      i += 1
    list.filterInPlace(agenda => !agenda.isOver)

  private def serve(agenda: Agenda, seconds: Double): Unit =
    agenda.next = 0
    while agenda.next < agenda.tasks.length do
      val task = agenda.tasks(agenda.next)
      agenda.next += 1
      task.step(seconds)
      // What it has done may have been the end of it.
      if task.isDone then remove(agenda.node, task)

/** CCScheduler with CCActionManager. */
final class Scheduler:
  private[cocos] val actions: Rounds = Rounds()
  /** What cocos2d calls updates: only particles have them. */
  private[cocos] val updates: Rounds = Rounds()
  private[cocos] val timers: Rounds = Rounds()

  def step(seconds: Double): Unit =
    actions.step(seconds)
    updates.step(seconds)
    timers.step(seconds)

  private[cocos] def forget(node: Node): Unit =
    actions.removeAll(node)
    timers.removeAll(node)
    updates.removeAll(node)
