const plot = document.querySelector(".oscillator-plot");
if (plot) {
  const shape = plot.querySelector("select");
  const frequency = plot.querySelector("input");
  const display = plot.querySelector("output");
  const svg = plot.querySelector("svg");
  const trace = svg.querySelector(".plot-wave");
  const functions = {
    sine: (phase) => Math.sin(2 * Math.PI * phase),
    triangle: (phase) => 1 - 4 * Math.abs(phase - 0.5),
    square: (phase) => phase < 0.5 ? 1 : -1,
    saw: (phase) => 2 * phase - 1,
  };

  function draw() {
    const hz = frequency.valueAsNumber;
    const wave = functions[shape.value];
    const cycles = hz / 100;
    const points = [];
    function point(cycle, value) {
      const x = 37 + 308 * cycle / cycles;
      const y = 75 - 57 * value;
      points.push(`${x.toFixed(2)},${y.toFixed(2)}`);
    }

    if (shape.value === "square" || shape.value === "saw") {
      const step = shape.value === "square" ? 0.5 : 1;
      point(0, wave(0));
      for (let edge = step; edge <= cycles; edge += step) {
        const phase = edge % 1;
        const before = shape.value === "saw" ? 1 : phase ? 1 : -1;
        point(edge, before);
        point(edge, wave(phase));
      }
      point(cycles, wave(cycles % 1));
    } else {
      for (let i = 0; i <= 500; i++) {
        const cycle = cycles * i / 500;
        point(cycle, wave(cycle % 1));
      }
    }
    trace.setAttribute("d", `M${points.join("L")}`);
    display.value = `${hz} Hz`;
    svg.querySelector("title").textContent =
      `${shape.selectedOptions[0].text} at ${hz} Hz over 10 milliseconds`;
  }

  shape.addEventListener("change", draw);
  frequency.addEventListener("input", draw);
  draw();
  plot.querySelector(".oscillator-controls").hidden = false;
  svg.removeAttribute("hidden");
}
