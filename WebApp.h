#pragma once
#include <Arduino.h>
static const char WEB_APP[] PROGMEM = R"LLJS(
'use strict';
const $ = selector => document.querySelector(selector);
const home = location.pathname === '/';
const adminView = /^\/admin\/?$/.test(location.pathname);
const view = home ? 'user' : adminView ? 'admin' : 'dash';
const app = $('#app');
const label = {free:'Available', payment:'Reserved', correction:'Reference needed', review:'In review',
  active:'In use', clock:'Clock paused', expired:'Awaiting clearance', unavailable:'Unavailable'};
let station, mine = null, desk = null, chosen = 0, planId = 1, accessId = 0;
let lastRender = '', revision = 0, busy = false, sampledAt = 0, noticeTimer = 0;
let lastUnlock = null, previousOrder = '', walletOpen = false;
const draft = {pin:'', reference:'', receiver:'', title:''};
const esc = value => String(value == null ? '' : value).replace(/[&<>"']/g,
  c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const two = n => String(n).padStart(2,'0');
const money = n => 'PKR ' + Number(n).toLocaleString('en-PK');
const clockText = n => Math.floor(n / 60) + ':' + two(n % 60);
const statePill = state => `<span class="pill ${esc(state)}">${esc(label[state] || 'Unavailable')}</span>`;
const fact = (name,value) => `<div class="fact"><dt>${esc(name)}</dt><dd>${esc(value)}</dd></div>`;
const arrow = '<span class="arrow" aria-hidden="true">→</span>';
document.querySelector('[data-view="'+view+'"]').setAttribute('aria-current','page');
document.title = ({user:'Rent & unlock',dash:'Dashboard',admin:'Admin'})[view] + ' | LockerLab';

function notify(text, bad=false) {
  const node = $('#notice');
  node.hidden = false;
  node.classList.toggle('bad',bad);
  node.textContent = text;
  clearTimeout(noticeTimer);
  noticeTimer = setTimeout(() => { node.hidden = true; }, bad ? 8500 : 4800);
}
async function api(path, values) {
  const options = {cache:'no-store', credentials:'same-origin'};
  if (values !== undefined) {
    options.method = 'POST';
    options.headers = {'X-Locker-Action':'station','Content-Type':'application/x-www-form-urlencoded'};
    options.body = new URLSearchParams(values).toString();
  }
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(),8000);
  try {
    const response = await fetch(path,{...options, signal:controller.signal});
    if (response.status === 401) throw new Error('Open Admin and sign in with the credentials in Serial Monitor.');
    const data = await response.json();
    if (!response.ok) throw new Error(data.error || 'The station could not complete that action.');
    return data;
  } finally { clearTimeout(timer); }
}
function connectState(good, text='') {
  const online = $('#online'), warning = $('#warning');
  online.classList.toggle('live',good);
  online.textContent = good ? (station.practice ? 'Practice station' : 'Station online') : 'Reconnecting';
  warning.hidden = good;
  if (!good) warning.textContent = text || 'Reconnect to LockerLab Wi-Fi and keep this browser open.';
}
async function refresh() {
  if (busy) return;
  const ticket = ++revision;
  try {
    const s = await api('/api/status');
    const m = home ? (await api('/api/me')).booking : null;
    let a = adminView ? await api('/admin/data') : null;
    if (a && !a.clock) {
      await api('/admin/clock',{utc:Date.now()});
      a = await api('/admin/data');
    }
    if (ticket !== revision || busy) return;
    station = s; mine = m; desk = a; sampledAt = performance.now();
    connectState(true);
    const order = mine ? mine.order : '';
    if (previousOrder !== order) {
      draft.pin = ''; draft.reference = ''; accessId = mine ? mine.id : 0; lastUnlock = null;
      previousOrder = order;
    }
    if (!s.lockers.some(l => l.id === chosen && l.state === 'free'))
      chosen = (s.lockers.find(l => l.state === 'free') || {id:0}).id;
    if (!s.plans.some(p => p.id === planId)) planId = s.plans[0].id;
    render();
    timers();
  } catch(err) {
    if (ticket === revision) connectState(false, 'Station update failed. ' + err.message + ' Reconnect to LockerLab and reopen this page.');
  }
}
function stats(items) {
  const count = item => items.filter(l => item.includes(l.state)).length;
  return `<div class="stats">${[['Available',['free']],['Reserved',['payment','correction','review']],
    ['In use / clearance',['active','clock','expired']]].map(([name,states]) =>
    `<div class="stat"><b>${two(count(states))}</b><span>${esc(name)}</span></div>`).join('')}</div>`;
}
function pageHead(kicker,heading,sub) {
  return `<div class="pagehead"><div class="eyebrow">${esc(kicker)}</div><h1>${esc(heading)}</h1><p>${esc(sub)}</p></div>`;
}
function rack() {
  const free = station.lockers.filter(l => l.state === 'free').length;
  const doors = station.lockers.map(l => {
    const selected = chosen === l.id && l.state === 'free';
    const status = selected ? 'Selected' : (l.state === 'free' ? 'Available' : 'In use');
    return `<button type="button" class="door" id="door-${l.id}" data-door="${l.id}" aria-pressed="${selected}"
      aria-label="Locker ${two(l.id)}, ${esc(label[l.state])}" ${l.state !== 'free' ? 'disabled' : ''}>
      <span class="vents" aria-hidden="true"></span><strong>${two(l.id)}</strong><small>${status}</small></button>`;
  }).join('');
  return `<section class="hero"><div><div class="eyebrow">Locker station</div><h1>Choose your locker.</h1>
    <p>Select an available door, then a rental plan. Your time starts when the operator approves your transfer.</p>
    <span class="availability">${free} of ${station.lockers.length} lockers available</span></div>
    <div class="rackarea"><div class="rack" role="group" aria-label="Choose a locker">${doors}</div>
    <span class="rackcaption">${free ? 'Tap a door to select your locker' : 'Check the dashboard for availability'}</span></div></section>`;
}
function planCard() {
  const cards = station.plans.map(p => `<label class="plan ${p.id === planId ? 'chosen' : ''}">
    <input type="radio" name="plan" id="plan-${p.id}" value="${p.id}" ${p.id === planId ? 'checked' : ''}>
    <span><strong>${esc(p.label)}</strong><small>${p.minutes} ${p.minutes === 1 ? 'minute' : 'minutes'}</small></span>
    <span class="amount"><i>PKR</i>${p.amount}</span></label>`).join('');
  return `<section class="card"><div class="headrow"><div><h2>Rental plan</h2>
    <p class="support">${chosen ? 'Selected door · Locker '+two(chosen) : 'All lockers are currently occupied.'}</p></div></div>
    <form id="reserve"><fieldset class="plans"><legend class="sr">Choose a rental plan</legend>${cards}</fieldset>
    <button class="btn wide accent" ${chosen ? '' : 'disabled'}>Continue to payment ${arrow}</button></form></section>`;
}
function accessCard() {
  const selected = accessId || (mine ? mine.id : station.lockers[0].id);
  return `<section class="card side"><div class="eyebrow">Locker access</div><h2>Enter your code</h2>
    <p class="support">Use the six digits issued for your locker.</p><form id="unlock">
    <label class="label" for="accessLocker">Locker number</label><select id="accessLocker" name="locker">
    ${station.lockers.map(l => `<option value="${l.id}" ${selected === l.id ? 'selected' : ''}>Locker ${two(l.id)}</option>`).join('')}</select>
    <label class="label" for="pin">Six-digit access code</label><input class="field pininput" id="pin" type="password"
    name="code" inputmode="numeric" pattern="[0-9]{6}" minlength="6" maxlength="6" placeholder="••••••" autocomplete="off" required>
    <button class="btn wide quiet">Unlock locker ${arrow}</button></form>
    ${lastUnlock ? `<div class="message" role="status" id="unlockNote"></div>` : ''}</section>`;
}
function summary(b) {
  return `<aside class="card side"><div class="eyebrow">Your reservation</div><h2>Locker ${two(b.id)}</h2>
    <dl class="facts">${fact('Plan',b.plan)}${fact('Duration',b.minutes+' min')}\n${fact('Amount',money(b.amount))}
    ${fact('Booking ID',b.order)}</dl><p class="help">Keep this booking ID and return in the same browser if you switch networks.</p></aside>`;
}
function steps(b) {
  const current = ['payment','correction'].includes(b.state) ? 0 : b.state === 'review' ? 1 : 2;
  return `<ol class="steps" aria-label="Booking progress">${['Transfer','Verification','Access code'].map((name,i) =>
    `<li ${i === current ? 'aria-current="step"' : ''}><b>${i + 1}</b>${name}</li>`).join('')}</ol>`;
}
function transferCard(b) {
  const instructions = station.practice ?
    '<div class="message">Practice mode. Use a made-up transfer ID to rehearse the operator review. No money is needed.</div>' :
    `<div class="paybox"><div class="micro">Easypaisa transfer</div><div class="bigamount">${esc(money(b.amount))}</div>
      <div class="rule"></div><div class="small">Receiving mobile number</div>
      <div class="between"><strong class="receiver mono" id="payNumber">${esc(b.receiver)}</strong>
      <button type="button" class="btn alt smallbtn" data-action="copy">Copy</button></div>
      <p>${esc(b.title)}</p></div><p class="support">Send the exact amount in your Easypaisa app. Check the account title there. Use mobile data or another internet connection, then rejoin LockerLab in this browser.</p>`;
  return `<section class="card"><div class="eyebrow">Payment details</div><h2>${station.practice ? 'Practice transfer' : 'Pay with Easypaisa'}</h2>
    ${b.state === 'correction' ? '<div class="banner">The operator returned your reference. Check the original receipt and submit the correct ID. Only one transfer is needed.</div>' : ''}
    ${instructions}<form id="referenceForm"><label class="label" for="reference">Transaction ID</label>
    <input class="field" id="reference" name="reference" placeholder="ID from your transfer receipt" minlength="6" maxlength="48" required autocomplete="off">
    <button class="btn wide">Submit for verification ${arrow}</button></form>
    <div class="actions"><button class="btn alt smallbtn" data-action="drop">Cancel unpaid booking</button></div></section>`;
}
function bookingPage(b) {
  const start = steps(b);
  if (['payment','correction'].includes(b.state)) return pageHead('Renter checkout','Complete your transfer','Your locker stays reserved while you make the payment.') +
    start + `<div class="workspace checkout">${transferCard(b)}${summary(b)}</div>`;
  if (b.state === 'review') return pageHead('Renter checkout','Waiting for approval','Your transfer reference has been sent to the operator.') +
    start + `<div class="workspace checkout"><section class="card"><div class="eyebrow">Payment verification</div><h2>Under review</h2>
    <dl class="facts">${fact('Submitted ID',b.reference)}${fact('Expected amount',money(b.amount))}</dl>
    <p class="support">Keep this page open on LockerLab Wi-Fi. Your six-digit code will appear here automatically once the operator approves.</p></section>${summary(b)}</div>`;
  if (b.state === 'active') return pageHead('Renter access','Your locker is ready','Enter six digits on the physical keypad. The sixth digit checks the code automatically. Press * to clear a partial entry.') + start +
    `<div class="workspace checkout"><section class="card"><div class="between"><h2>Locker ${two(b.id)}</h2>${statePill(b.state)}</div>
    <div class="lcdcase"><div class="lcd"><div class="micro">Locker ${two(b.id)} · access code</div><output id="lcdCode" aria-live="polite" aria-label="Your six-digit locker code">${esc(b.code)}</output></div></div>
    <div class="message" role="status" id="keyFeedback" aria-live="polite"></div>
    <dl class="facts">${fact('Plan',b.plan)}<div class="fact"><dt>Time remaining</dt><dd class="mono" data-timer="${b.id}"></dd></div>
    ${fact('Booking ID',b.order)}</dl></section>${accessCard()}</div>`;
  const waiting = b.state === 'clock';
  return pageHead('Renter access',waiting ? 'Waiting for station time' : 'Your rental has ended',
    waiting ? 'Ask the operator to reopen Admin after the board restart. This page will update automatically.' :
    'The code has expired. The operator can return the locker to service after checking it is empty.') +
    `<div class="workspace checkout">${summary(b)}${accessCard()}</div>`;
}
function dashboard() {
  return pageHead('Station dashboard','Locker status','Live availability and latch state for each locker.') + stats(station.lockers) +
    `<div class="deck">${station.lockers.map(l => `<section class="card"><div class="eyebrow">Locker</div>
      <div class="headrow"><span class="slotid">${two(l.id)}</span>${statePill(l.state)}</div>
      <dl class="facts">${fact(l.simulated ? 'Simulated latch' : 'Latch output',l.open ? 'RELEASE ACTIVE' : 'IDLE')}
      ${l.state === 'active' ? `<div class="fact"><dt>Time left</dt><dd class="mono" data-timer="${l.id}"></dd></div>` : ''}
      </dl></section>`).join('')}</div>`;
}
function actionButton(b,action,title,main=false) {
  return `<button class="btn ${main ? 'accent' : 'alt'} smallbtn" data-decision="${action}" data-locker="${b.id}">${esc(title)}</button>`;
}
function reviewRow(b) {
  return `<div class="reviewitem"><div class="between"><h3>Locker ${two(b.id)}</h3>${statePill(b.state)}</div>
    <dl class="facts compact">${fact('Transfer ID',b.reference)}${fact('Amount to verify',money(b.amount))}
    ${station.practice ? '' : fact('Paid to',b.receiver+' · '+b.title)}${fact('Booking ID',b.order)}</dl>
    <div class="actions">${actionButton(b,'approve',station.practice?'Approve practice payment':'Approve received payment',true)}
    ${actionButton(b,'return','Return for correction')}</div></div>`;
}
function deskRow(b) {
  let action = '';
  if (b.state === 'expired') action = actionButton(b,'clear','Mark empty & available');
  if (b.state === 'payment' || b.state === 'correction') action = actionButton(b,'cancel','Close unpaid booking');
  return `<div class="reviewitem"><div class="between"><h3>Locker ${two(b.id)}</h3>${statePill(b.state)}</div>
    <p class="tagline break">${esc(b.order)} · ${esc(b.plan)}${b.minutes ? ' · '+esc(money(b.amount)) : ''}</p>
    ${b.reference ? `<p class="small break">Transfer ID &nbsp;<b>${esc(b.reference)}</b></p>` : ''}
    ${b.state === 'active' ? `<p class="small">Time left &nbsp;<b class="mono" data-timer="${b.id}"></b></p>` : ''}
    ${action ? '<div class="actions">'+action+'</div>' : ''}</div>`;
}
function adminPage() {
  const review = desk.bookings.filter(b => b.state === 'review');
  const others = desk.bookings.filter(b => b.state !== 'review');
  return pageHead('Operator desk','Payment approvals',station.practice ? 'Practice station. Confirm the rehearsal reference to generate a test code.' :
    'Compare each transfer ID, amount and recipient with the incoming transaction in your own Easypaisa account.') +
    `<div class="desk"><div class="stack"><section class="card"><div class="headrow"><h2>Review queue</h2><span class="pill review">${review.length} pending</span></div>
      ${review.length ? review.map(reviewRow).join('') : '<p class="emptystate">No transfers are waiting for approval.</p>'}</section>
      <section class="card"><h2>Locker management</h2>${others.length ? others.map(deskRow).join('') : '<p class="emptystate">No other open bookings.</p>'}</section></div>
      <aside class="card side"><div class="eyebrow">Checkout settings</div><h2>Receiving account</h2>
      <dl class="facts">${fact('Mobile number',desk.receiver)}${fact('Account title',desk.title)}</dl>
      <details id="walletDetails" ${walletOpen ? 'open' : ''}><summary>Edit receiving details</summary>
      <form id="walletForm"><label for="receiver" class="label">Easypaisa mobile number</label>
      <input id="receiver" class="field" type="tel" pattern="03[0-9]{9}" maxlength="11" inputmode="numeric" required>
      <label for="title" class="label">Account title</label><input id="title" class="field" maxlength="64" required>
      <button class="btn wide">Save receiving details</button></form></details>
      <p class="help">Changes apply to new bookings. Existing bookings keep their original receiving details.</p></aside></div>`;
}
function render(force=false) {
  const key = JSON.stringify([view,station.plans,station.practice,station.lockers.map(l => [l.state,l.open]),
    mine && [mine.order,mine.state,mine.reference,mine.code,mine.amount,mine.receiver,mine.title],
    desk && [desk.receiver,desk.title,desk.bookings.map(b => [b.order,b.state,b.reference])],chosen,planId,lastUnlock]);
  if (!force && key === lastRender) return;
  lastRender = key;
  const focused = document.activeElement && document.activeElement.id;
  const selection = focused && document.activeElement.selectionStart;
  if ($('#walletDetails')) walletOpen = $('#walletDetails').open;
  app.innerHTML = home ? (mine ? bookingPage(mine) : rack() + '<div class="workspace">'+planCard()+accessCard()+'</div>') :
    adminView ? adminPage() : dashboard();
  app.setAttribute('aria-busy','false');
  for (const id of ['pin','reference','receiver','title']) {
    const input = document.getElementById(id);
    if (input) input.value = draft[id] || (desk && ['receiver','title'].includes(id) ? desk[id] : '');
  }
  if (focused) {
    const input = document.getElementById(focused);
    if (input) {
      input.focus({preventScroll:true});
      if (typeof selection === 'number' && ['text','password','tel'].includes(input.type)) input.setSelectionRange(selection,selection);
    }
  }
}
function timers() {
  if (!station) return;
  const elapsed = Math.floor((performance.now()-sampledAt)/1000);
  document.querySelectorAll('[data-timer]').forEach(node => {
    const slot = station.lockers.find(l => l.id === Number(node.dataset.timer));
    const seconds = Math.max(0,(slot ? slot.seconds : 0)-elapsed);
    node.textContent = clockText(seconds);
  });
  if (mine && mine.state === 'active' && $('#lcdCode') && mine.seconds-elapsed <= 0) $('#lcdCode').textContent = '------';
  const keyFeedback = $('#keyFeedback');
  if (keyFeedback && mine) {
    const note = mine.seconds <= elapsed ? 'Rental ended.' :
      (mine.padNote || 'Keypad ready') + (mine.padEcho ? ' · ' + mine.padEcho.padEnd(6,'_') : '');
    if (keyFeedback.textContent !== note) keyFeedback.textContent = note;
  }
  if (lastUnlock && $('#unlockNote')) {
    const sec = Math.max(0,Math.ceil((lastUnlock.until-performance.now())/1000));
    $('#unlockNote').textContent = (lastUnlock.simulated ? 'Simulated latch' : 'Latch output') + ' · Locker '+two(lastUnlock.id) +
      (sec ? ' active for '+sec+' s.' : ' release pulse ended.');
  }
}
async function act(work) {
  if (busy) return;
  busy = true; ++revision;
  app.setAttribute('aria-busy','true');
  try { await work(); }
  catch(err) { notify(err.message,true); }
  finally {
    busy = false; app.setAttribute('aria-busy','false');
    await refresh();
  }
}
async function copyReceiver() {
  const node = $('#payNumber');
  if (!node) return;
  try {
    if (window.isSecureContext && navigator.clipboard) await navigator.clipboard.writeText(node.textContent);
    else {
      const range = document.createRange(); range.selectNodeContents(node);
      const selection = window.getSelection(); selection.removeAllRanges(); selection.addRange(range);
      if (!document.execCommand('copy')) throw new Error('copy');
      selection.removeAllRanges();
    }
    notify('Receiving number copied.');
  } catch { notify('Select and copy the receiving number shown on the page.'); }
}
app.addEventListener('input',e => {
  if (Object.prototype.hasOwnProperty.call(draft,e.target.id)) draft[e.target.id] = e.target.value;
});
app.addEventListener('change',e => {
  if (e.target.name === 'plan') {
    planId = Number(e.target.value);
    document.querySelectorAll('.plan').forEach(el => el.classList.toggle('chosen',el.querySelector('input').checked));
  }
  if (e.target.id === 'accessLocker') accessId = Number(e.target.value);
});
app.addEventListener('click',e => {
  const button = e.target.closest('button');
  if (!button || busy) return;
  if (button.dataset.door) { chosen = Number(button.dataset.door); render(true); timers(); return; }
  if (button.dataset.action === 'copy') { copyReceiver(); return; }
  if (button.dataset.action === 'drop' && mine && confirm('Cancel this reservation only if you have not sent money. Continue?')) {
    act(async() => { await api('/api/drop',{order:mine.order}); notify('Unpaid booking cancelled.'); });
  }
  if (!button.dataset.decision || !desk) return;
  const b = desk.bookings.find(item => item.id === Number(button.dataset.locker));
  if (!b) return;
  const d = button.dataset.decision;
  const text = {approve:station.practice ? 'Approve this practice transfer?' :
      'Have you verified '+money(b.amount)+' received with transaction ID '+b.reference+' in your own Easypaisa account?',
    return:'Return this ID to the renter for correction?',cancel:'Close this booking only if you have verified no transfer was received. Continue?',
    clear:'Have you checked that Locker '+two(b.id)+' is empty and ready to rent?'};
  if (!confirm(text[d])) return;
  act(async() => {
    await api('/admin/decision',{locker:b.id,order:b.order,reference:b.reference,decision:d});
    notify(d === 'approve' ? 'Payment approved. The renter’s code is ready.' : 'Booking updated.');
  });
});
app.addEventListener('submit',e => {
  e.preventDefault();
  const form = e.target;
  if (!form.reportValidity()) return;
  act(async() => {
    if (form.id === 'reserve') {
      await api('/api/reserve',{locker:chosen,plan:planId});
      window.scrollTo(0,0);
    } else if (form.id === 'referenceForm' && mine) {
      await api('/api/submit',{order:mine.order,reference:$('#reference').value});
      draft.reference=''; window.scrollTo(0,0); notify('Transfer ID sent for review.');
    } else if (form.id === 'unlock') {
      const result = await api('/api/unlock',{locker:$('#accessLocker').value,code:$('#pin').value});
      draft.pin=''; $('#pin').value='';
      lastUnlock = {id:result.id,simulated:result.simulated,until:performance.now()+result.seconds*1000};
      notify(station.practice ? 'Unlocked in practice. Output active.' : 'Unlock signal sent.'); render(true); timers();
    } else if (form.id === 'walletForm') {
      const receiver=$('#receiver').value.trim(), title=$('#title').value.trim();
      if (!confirm('Use '+receiver+' · '+title+' for NEW bookings?')) return;
      await api('/admin/receiver',{receiver,title});
      draft.receiver=''; draft.title=''; $('#walletDetails').open=false; walletOpen=false;
      notify('Receiving details saved for new bookings.');
    }
  });
});
async function poll() {
  await refresh();
  setTimeout(poll,document.hidden ? 6000 : (home && mine && mine.state === 'active' ? 700 : 2000));
}
document.addEventListener('visibilitychange',() => { if (!document.hidden) refresh(); });
window.addEventListener('online',() => refresh());
setInterval(timers,500);
poll();
)LLJS";
