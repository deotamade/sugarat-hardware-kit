// Browsers slow page timers in background tabs. Worker timers keep key presses and waits accurate.
onmessage = ({ data }) => { setTimeout(() => postMessage(data.id), data.ms) }
