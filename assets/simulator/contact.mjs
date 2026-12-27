// Time one touch contact on the guest clock. Host timers cannot do this: the guest runs slower or
// faster than wall time, so a short host press can reach the firmware as a long press.
const minimumMs = 55;   // the firmware polls touch at this resolution or better
const moveMs = 15;

/** `touch(x, y, down)` delivers one sample to the guest; `done(id)` reports a finished timed press. */
export function createContact(touch, done) {
  let press, downAt = 0, movedAt = 0;
  function release() {
    if (!press) return;
    const { endX, endY, id } = press;
    press = undefined;
    touch(endX, endY, false);
    if (id !== undefined) done(id);
  }
  return {
    // A live sample from the pointer. An early lift waits until the firmware could have seen the contact.
    sample(x, y, down, first, now) {
      if (down) {
        if (first) { release(); downAt = now; }
        touch(x, y, true);
      } else if (now - downAt >= minimumMs) touch(x, y, false);
      else press = { x, y, endX: x, endY: y, start: downAt, ms: minimumMs };
    },
    // A complete tap, hold or straight swipe.
    press({ x, y, endX, endY, ms, id }, now) {
      release();
      downAt = movedAt = now;
      touch(x, y, true);
      press = { x, y, endX, endY, ms: Math.max(minimumMs, ms), start: now, id };
    },
    advance(now) {
      if (!press) return;
      const progress = (now - press.start) / press.ms;
      if (progress >= 1) { release(); return; }
      if ((press.x === press.endX && press.y === press.endY) || now - movedAt < moveMs) return;
      movedAt = now;
      touch(Math.round(press.x + (press.endX - press.x) * progress), Math.round(press.y + (press.endY - press.y) * progress), true);
    },
    reset() { press = undefined; },
  };
}
