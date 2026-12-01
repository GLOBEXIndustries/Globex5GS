const scale = [1, 1000, 1000000, 1000000000, 1000000000000];
const maxBps = BigInt('9223372036854775807');

function wholeNumber(value, maximum) {
  if (typeof value === 'string' && /^[0-9]+$/.test(value))
    value = Number(value);
  if (!Number.isSafeInteger(value) || value < 0 || value > maximum)
    throw new RangeError('Bitrate values and units must be nonnegative whole numbers in range.');
  return value;
}

function bitrateDirection() {
  return {
    value: { $type: Number, set: value => wholeNumber(value, Number.MAX_SAFE_INTEGER) },
    unit: { $type: Number, set: value => wholeNumber(value, scale.length - 1) }
  };
}

function checkObject(value, name) {
  if (!value || typeof value !== 'object' || Array.isArray(value))
    throw new TypeError('Expected ' + name + ' to be an object.');
  if (Object.keys(value).some(key => key.includes('.')))
    throw new TypeError('Use nested objects to update bitrate fields.');
}

function checkList(value, name) {
  if (value === undefined)
    return [];
  if (!Array.isArray(value))
    throw new TypeError('Expected ' + name + ' to be an array.');
  return value;
}

function checkAggregate(aggregate, requirePair) {
  if (aggregate === undefined)
    return;
  checkObject(aggregate, 'bitrate');

  ['uplink', 'downlink'].forEach(direction => {
    const configured = aggregate[direction];
    if (configured === undefined)
      return;
    checkObject(configured, 'directional bitrate');
    if (requirePair && (configured.value === undefined) !== (configured.unit === undefined))
      throw new TypeError('Send both value and unit when updating a bitrate.');
    const unit = configured.unit === undefined ? 0 : wholeNumber(configured.unit, scale.length - 1);
    if (configured.value === undefined)
      return;
    const value = wholeNumber(configured.value, Number.MAX_SAFE_INTEGER);
    if (BigInt(value) * BigInt(scale[unit]) > maxBps)
      throw new RangeError('Bitrate exceeds the signed 64-bit range after unit conversion.');
  });
}

function checkBitrates(document, requirePair = false) {
  if (!document || typeof document !== 'object')
    return;
  checkObject(document, 'subscriber or profile');
  checkAggregate(document.ambr, requirePair);
  checkList(document.slice, 'slice').forEach(slice => {
    checkObject(slice, 'slice');
    checkList(slice.session, 'session').forEach(session => {
      checkObject(session, 'session');
      checkAggregate(session.ambr, requirePair);
      checkList(session.pcc_rule, 'PCC rule').forEach(rule => {
        checkObject(rule, 'PCC rule');
        if (rule.qos) {
          checkObject(rule.qos, 'QoS');
          checkAggregate(rule.qos.mbr, requirePair);
          checkAggregate(rule.qos.gbr, requirePair);
        }
      });
    });
  });
}

module.exports = { bitrateDirection, checkBitrates };
