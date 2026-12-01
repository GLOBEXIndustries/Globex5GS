const assert = require('assert').strict;
const { checkBitrates } = require('./models/bitrate');
const Subscriber = require('./models/subscriber');
const Profile = require('./models/profile');

const rates = [1000000000, 2000000000, 2147483647, 4294967295, 5000000000,
  6000000000, 10000000000, 20000000000, 25000000000, 4000000000000];

rates.forEach(rate => {
  const ambr = { downlink: { value: rate, unit: 0 }, uplink: { value: rate, unit: 0 } };
  const slice = [{ sst: 1, session: [{ name: 'internet', ambr }] }];
  checkBitrates({ ambr, slice });
  [new Subscriber({ imsi: '001010123456789', ambr, slice }),
    new Profile({ title: 'Bitrate unit fixture', ambr, slice })].forEach(document => {
    assert.equal(document.validateSync(), undefined);
    assert.equal(document.ambr.downlink.value, rate);
    assert.equal(document.slice[0].session[0].ambr.uplink.value, rate);
  });
});

[-1, 20.5, 9007199254740992, '20.5', '9e18', NaN].forEach(value => {
  assert.throws(() => checkBitrates({ ambr: { uplink: { value, unit: 3 } } }));
  const doc = new Subscriber({ imsi: '001010123456789', ambr: { uplink: { value, unit: 3 } } });
  assert.ok(doc.validateSync().errors['ambr.uplink.value']);
});

assert.throws(() => checkBitrates({ ambr: { downlink: { value: 20, unit: 5 } } }));
assert.throws(() => checkBitrates({ ambr: { downlink: { value: Number.MAX_SAFE_INTEGER, unit: 4 } } }));
assert.throws(() => checkBitrates({ slice: [{ session: [{ pcc_rule: [
  { qos: { gbr: { downlink: { value: '9007199254740992', unit: 0 } } } }
] }] }] }));
assert.throws(() => checkBitrates({ ambr: { downlink: { value: 20000000000 } } }, true));
assert.throws(() => checkBitrates({ 'slice.0.session.0.ambr.uplink.unit': 4 }, true));
assert.throws(() => checkBitrates({ slice: [{ 'session.0.ambr.uplink.unit': 4 }] }, true));
checkBitrates({ ambr: { downlink: { value: '20', unit: '3' } } }, true);
checkBitrates({ title: 'Independent change' }, true);
console.log('WebUI bitrate models and request validation passed.');
