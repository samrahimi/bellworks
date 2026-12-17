// These are ordinary Workshop projects. The input switches set the input
// rails, then the simulator decides which receptors fire and bells ring.
export function circuit(id, bits, chance = .65, threshold = 50) {
  const pieces = [];
  function put(id, x, y, z, dir = 0, settings) {
    const p = {id, x, y, z, dir};
    if (settings) p.settings = settings;
    pieces.push(p);
  }
  const project = {version:2, width:18, depth:8, marbles:1, interval:1.5, pieces};
  if (id === 'accumulator') {
    // A closed input replaces a three-unit rail with a pulse absorber. Both
    // gates still release, and the same shared device handles every pattern.
    project.marbles = 2;
    for (const z of [-1.5, 1.5]) put('start', -7.5, 3.25, z);
    for (const [i,z] of [-1.5, 1.5].entries()) {
      if (bits[i]) put('straight', -5.5, 2.75, z, 0, {length:3});
      else put('synapse', -5.5, 2.75, z, 0, {threshold:120});
    }
    put('accumulator', -2.5, 2.75, -1.5, 0, {threshold});
    put('bell', 3.5, 2.75, 0);
    return project;
  }
  if (id === 'branch') {
    project.marbles = 8;
    put('start', -7.5, 3.25, 0);
    put('branch', -5.5, 2.75, 0, 0, {leftChance:chance});
    put('boost', -1.5, 2.75, -1.5, 0, {strength:8});
    put('wheel', -1.5, 2.75, 1.5);
    for (const z of [-1.5, 1.5]) {
      put('synapse', .5, 2.75, z, 0, {threshold:50});
      put('bell', 3.5, 2.75, z);
    }
    return project;
  }

  const majority = id === 'majority', xor = id === 'xor';
  const count = majority ? 3 : 2;
  if (majority || xor) project.width = 20;
  if (xor) project.depth = 10;
  let x = xor ? -3.5 : majority ? -8.5 : -7;
  let y = majority ? 5.25 : 4.25;
  let z = xor ? -2.5 : 0;
  put('start', x, y, z);
  x += 2;
  y -= .5;
  function input(i, reverse = false) {
    const rise = bits[i] ? (reverse ? 1 : -1) : 0;
    put(rise ? (reverse ? 'rise' : 'slope') : 'straight', x, y, z, reverse ? 2 : 0,
        {length:2.5, rise});
    x += reverse ? -2.5 : 2.5;
    y += rise;
  }
  for (let i = 0; i < count; ++i) input(i);
  // Each active input supplies one metre of gravitational potential energy.
  // At this receptor, 0, 1 and 2 active inputs yield about 37, 52 and 63 N.
  put('synapse', x, y, z, 0, {threshold:id === 'or' || xor ? 44 : 57});
  x += 3;
  if (xor) {
    // The first neuron requires at least one high input. Normalize its pulse
    // and send it back up the same inputs, now acting as negative weights.
    put('return-right', x, y, z, 0, {radius:2.5});
    z += 5;
    put('boost', x, y, z, 2, {length:3, strength:8});
    x -= 3;
    input(1, true);
    input(0, true);
    put('synapse', x, y, z, 2, {threshold:65});
    x -= 3;
  }
  put('bell', x, y, z, xor ? 2 : 0);
  return project;
}
