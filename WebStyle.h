#pragma once
#include <Arduino.h>
static const char WEB_STYLE[] PROGMEM = R"LLCSS(
:root {
  color-scheme:light;
  --ink:#18322f;
  --sub:#516760;
  --deep:#123634;
  --dark:#102e2c;
  --accent:#ddf783;
  --paper:#f7f7f1;
  --line:#d6dfd6;
  --white:#fff;
  --radius:22px;
  --shadow:0 8px 28px -21px #12383466;
  font:16px/1.5 LockerStationSans,Inter,"Segoe UI",system-ui,-apple-system,sans-serif;
  color:var(--ink);
  background:var(--paper);
}

* {
  box-sizing:border-box;
}

body {
  margin:0;
}

a {
  color:inherit;
}

button,input,select {
  font:inherit;
}

button {
  cursor:pointer;
}

button:disabled {
  cursor:not-allowed;
  opacity:.52;
}

button,input,select,summary,a {
  touch-action:manipulation;
}

button:focus-visible,a:focus-visible,summary:focus-visible,input:focus-visible,select:focus-visible {
  outline:3px solid #d89612;
  outline-offset:3px;
}

[hidden] {
  display:none!important;
}

.wrap {
  width:min(1120px,calc(100% - 48px));
  margin:0 auto;
}

.bar {
  background:var(--white);
  border-bottom:1px solid var(--line);
}

.top {
  min-height:76px;
  display:grid;
  grid-template-columns:1fr auto 1fr;
  align-items:center;
  gap:22px;
}

.brand {
  display:inline-flex;
  align-items:center;
  gap:10px;
  text-decoration:none;
  justify-self:start;
}

.brand b {
  font-size:24px;
  letter-spacing:-1.4px;
}

.brand b span {
  font-weight:520;
}

.mark {
  display:flex;
  gap:3px;
  align-items:center;
  background:var(--deep);
  padding:8px;
  border-radius:10px;
  width:38px;
  height:38px;
  transform:rotate(-3deg);
}

.mark i {
  height:17px;
  background:var(--accent);
  flex:1;
  border-radius:1px;
}

.mark i:nth-child(2) {
  height:21px;
}

.mark i:last-child {
  height:14px;
}

.top nav {
  display:flex;
  gap:4px;
  padding:4px;
  background:#eff2eb;
  border-radius:100px;
}

.top nav a {
  padding:7px 16px;
  text-decoration:none;
  color:var(--sub);
  border-radius:100px;
  font-size:14px;
  font-weight:650;
  white-space:nowrap;
}

.top nav a[aria-current] {
  color:var(--deep);
  background:white;
  box-shadow:0 2px 7px #1637311c;
}

.linkstate {
  justify-self:end;
  font-size:12px;
  font-weight:700;
  display:flex;
  align-items:center;
  gap:7px;
  color:var(--sub);
}

.linkstate:before,.dot:before {
  content:"";
  flex:none;
  width:8px;
  height:8px;
  background:#be8429;
  border-radius:50%;
}

.linkstate.live:before {
  background:#338b61;
  box-shadow:0 0 0 4px #e7f4e8;
}

.skip {
  position:absolute;
  left:12px;
  top:-76px;
  z-index:10;
  background:white;
  padding:10px;
}

.skip:focus {
  top:4px;
}

main.wrap {
  padding:30px 0 10px;
  min-height:75vh;
}

h1,h2,h3,p {
  margin:0;
}

h1,h2,h3 {
  line-height:1.1;
  text-wrap:balance;
}

h1 {
  font-size:clamp(39px,6vw,70px);
  letter-spacing:-.065em;
  line-height:.99;
}

h2 {
  font-size:clamp(23px,2.7vw,32px);
  letter-spacing:-.048em;
}

h3 {
  font-size:19px;
  letter-spacing:-.03em;
}

.eyebrow,.micro {
  font-family:ui-monospace,"Cascadia Mono",LockerStationSans,monospace;
  font-size:11px;
  letter-spacing:.1em;
  text-transform:uppercase;
  font-weight:700;
}

.eyebrow {
  display:flex;
  align-items:center;
  gap:8px;
  color:var(--sub);
  margin-bottom:14px;
}

.hero {
  position:relative;
  isolation:isolate;
  overflow:hidden;
  display:grid;
  grid-template-columns:minmax(0,1.05fr) minmax(285px,.95fr);
  align-items:center;
  gap:18px;
  padding:clamp(25px,4.4vw,50px);
  border-radius:26px;
  background:linear-gradient(115deg,#102c2b 10%,#1b4740 78%,#2f5f4c);
  color:#f4f8e8;
}

.hero:after {
  content:"";
  position:absolute;
  z-index:-1;
  inset:0 0 0 36%;
  opacity:.12;
  background:repeating-linear-gradient(130deg,transparent 0 42px,#a4c8a8 43px,transparent 44px);
}

.hero .eyebrow {
  color:#cae5be;
}

.hero .eyebrow:before {
  content:"";
  width:22px;
  height:2px;
  background:var(--accent);
}

.hero h1 {
  max-width:8.8em;
}

.hero p {
  max-width:37ch;
  color:#d2e2d5;
  margin:15px 0 19px;
}

.availability,.pill {
  display:inline-flex;
  align-items:center;
  gap:7px;
  font-weight:650;
  border-radius:100px;
}

.availability {
  border:1px solid #709386;
  background:#183e39;
  color:#effad9;
  padding:5px 12px;
  font-size:12px;
}

.availability:before {
  content:"";
  width:7px;
  height:7px;
  background:var(--accent);
  border-radius:50%;
}

.rackarea {
  display:flex;
  flex-direction:column;
  align-items:center;
  gap:10px;
}

.rack {
  width:min(100%,332px);
  display:grid;
  grid-template-columns:repeat(3,minmax(0,1fr));
  gap:4px;
  padding:6px;
  border-radius:8px;
  border:1px solid #668077;
  background:#193b33;
  box-shadow:9px 10px 0 #102e29,13px 24px 25px #061c18aa;
  transform:perspective(650px) rotateY(-8deg) rotateX(2deg);
}

.door {
  position:relative;
  display:flex;
  align-items:flex-start;
  flex-direction:column;
  min-height:157px;
  isolation:isolate;
  text-align:left;
  color:#19372f;
  border:1px solid #6f9783;
  border-radius:3px;
  padding:12px;
  background:linear-gradient(130deg,#abc4a9,#799e88);
  box-shadow:inset 0 1px #eef7d877,inset 3px 0 #cee1c24d;
}

.door:disabled {
  opacity:1;
  color:#c2d2c8;
  background:linear-gradient(125deg,#586b60,#485b51);
  border-color:#62796c;
}

.door[aria-pressed=true] {
  color:#233c17;
  border-color:#deefab;
  background:linear-gradient(125deg,#effa9f,#bbda70);
}

.door:not(:disabled):hover {
  filter:brightness(1.08);
}

.vents {
  width:23px;
  height:9px;
  background:repeating-linear-gradient(to bottom,currentColor 0 1px,transparent 1px 4px);
  opacity:.65;
}

.door strong {
  font:740 clamp(24px,3.2vw,39px)/1.05 LockerStationSans,Inter,"Segoe UI",sans-serif;
  letter-spacing:-.075em;
  margin-top:12px;
}

.door:after {
  content:"";
  position:absolute;
  right:9px;
  top:46%;
  width:6px;
  height:26px;
  background:#2b4637;
  border:2px solid #445f49;
  border-radius:3px;
  box-shadow:1px 1px 2px #28413777;
}

.door small {
  margin-top:auto;
  font-size:9px;
  font-weight:750;
}

.rackcaption {
  font-size:11px;
  color:#c9decf;
  margin-top:6px;
}

.workspace {
  display:grid;
  grid-template-columns:minmax(0,1.46fr) minmax(260px,.92fr);
  gap:18px;
  margin-top:20px;
  align-items:start;
}

.card {
  background:white;
  border:1px solid var(--line);
  border-radius:var(--radius);
  box-shadow:var(--shadow);
  padding:clamp(19px,2.8vw,30px);
  min-width:0;
}

.side {
  background:#edf2e9;
}

.headrow,.between,.row {
  display:flex;
  align-items:center;
  justify-content:space-between;
  gap:12px;
}

.headrow {
  margin-bottom:17px;
}

.headrow p,.support,.muted {
  color:var(--sub);
  font-size:14px;
}

.support {
  margin-top:7px;
}

.small {
  font-size:12px;
  color:var(--sub);
}

.dot {
  display:inline-flex;
  align-items:center;
  gap:7px;
}

.plans {
  display:grid;
  gap:8px;
  border:0;
  margin:0;
  padding:0;
}

.plan {
  display:grid;
  grid-template-columns:auto 1fr auto;
  align-items:center;
  gap:12px;
  padding:12px 14px;
  cursor:pointer;
  border:1px solid var(--line);
  border-radius:12px;
  background:#fbfcf8;
}

.plan.chosen {
  background:#f3f8dc;
  border-color:#79994d;
  box-shadow:inset 0 0 0 1px #79994d;
}

.plan input {
  width:17px;
  height:17px;
  margin:0;
  accent-color:#2c573a;
}

.plan strong,.plan small {
  display:block;
}

.plan small {
  color:var(--sub);
  font-size:12px;
}

.amount {
  white-space:nowrap;
  font-weight:750;
  font-variant-numeric:tabular-nums;
}

.amount i {
  font:600 10px/1 ui-monospace,LockerStationSans,monospace;
  color:var(--sub);
  font-style:normal;
  margin-right:4px;
}

.label {
  display:block;
  font-size:13px;
  font-weight:700;
  margin:14px 0 5px;
}

.field,select {
  background:white;
  border:1px solid #acbcb2;
  border-radius:9px;
  padding:11px 12px;
  min-width:0;
  width:100%;
  color:var(--ink);
  font-size:16px;
}

.pininput {
  font:600 19px/1.2 ui-monospace,LockerStationSans,monospace;
  letter-spacing:.21em;
}

.btn {
  display:inline-flex;
  align-items:center;
  justify-content:center;
  gap:10px;
  min-height:43px;
  padding:9px 17px;
  border-radius:10px;
  border:1px solid var(--deep);
  color:white;
  background:var(--deep);
  text-decoration:none;
  font-weight:700;
  font-size:14px;
}

.btn:hover {
  filter:brightness(1.12);
}

.wide {
  width:100%;
  margin-top:15px;
}

.btn.alt {
  color:var(--deep);
  background:#fff;
  border-color:#b9c7bc;
}

.btn.quiet {
  background:transparent;
  color:var(--deep);
  border-color:#a2b5a6;
}

.btn.accent {
  background:var(--accent);
  color:#243915;
  border-color:#a9c766;
}

.btn.smallbtn {
  min-height:34px;
  padding:5px 11px;
  font-size:12px;
}

.arrow {
  font-size:18px;
  line-height:1;
}

.help {
  font-size:12px;
  color:var(--sub);
  margin-top:11px;
}

.rule {
  height:1px;
  background:var(--line);
  margin:18px 0;
}

.pagehead {
  padding:18px 0 23px;
}

.pagehead h1 {
  font-size:clamp(36px,5vw,56px);
}

.pagehead p {
  margin-top:12px;
  color:var(--sub);
  max-width:62ch;
}

.steps {
  display:flex;
  align-items:center;
  gap:10px;
  list-style:none;
  padding:0;
  margin:0 0 16px;
  flex-wrap:wrap;
}

.steps li {
  display:flex;
  gap:6px;
  align-items:center;
  color:#53695e;
  font-size:12px;
}

.steps li+li:before {
  content:"";
  width:18px;
  height:1px;
  background:#b6c6b8;
  margin-right:4px;
}

.steps b {
  display:grid;
  place-items:center;
  border-radius:50%;
  width:20px;
  height:20px;
  background:#e3eae0;
  font:600 11px ui-monospace,LockerStationSans,monospace;
}

.steps [aria-current] b {
  background:var(--deep);
  color:white;
}

.steps [aria-current] {
  font-weight:750;
  color:var(--deep);
}

.checkout {
  margin-top:0;
}

.paybox {
  background:#f3f7e6;
  border:1px solid #d3dfb5;
  border-radius:14px;
  padding:15px 17px;
  margin:16px 0;
}

.paybox .micro {
  color:#4f6747;
}

.bigamount {
  font-weight:750;
  font-size:clamp(27px,4vw,39px);
  letter-spacing:-.055em;
}

.mono {
  font-family:ui-monospace,LockerStationSans,monospace;
  font-variant-numeric:tabular-nums;
}

.receiver {
  font-size:clamp(17px,3vw,23px);
  letter-spacing:.02em;
  overflow-wrap:anywhere;
}

.facts {
  display:grid;
  gap:0;
  margin:10px 0;
}

.fact {
  display:flex;
  align-items:baseline;
  justify-content:space-between;
  gap:14px;
  border-bottom:1px solid #e2e8df;
  padding:9px 0;
}

.fact dt {
  font-size:13px;
  color:var(--sub);
}

.fact dd {
  margin:0;
  text-align:right;
  font-weight:650;
  overflow-wrap:anywhere;
  min-width:0;
}

.facts.compact .fact {
  padding:6px 0;
}

.actions {
  display:flex;
  flex-wrap:wrap;
  gap:7px;
  margin-top:14px;
}

.message {
  background:#eef4df;
  padding:10px 13px;
  color:#344d2e;
  border-radius:9px;
  font-size:14px;
  margin:12px 0;
}

.banner {
  background:#fff1d3;
  color:#62450e;
  border:1px solid #dac797;
  border-radius:12px;
  padding:11px 15px;
  margin:0 0 15px;
  font-size:14px;
}

.lcdcase {
  background:#243c37;
  padding:11px;
  border-radius:13px;
  box-shadow:0 3px 7px #152f2a26;
  margin:18px 0;
}

.lcd {
  color:#233c27;
  border:2px solid #69864a;
  border-radius:5px;
  background-color:#cfdfaa;
  background-image:radial-gradient(#91a675 15%,transparent 16%);
  background-size:3px 3px;
  padding:14px 19px;
  box-shadow:inset 0 2px 7px #64804c50;
}

.lcd .micro {
  color:#385535;
}

.lcd output {
  display:block;
  line-height:1.2;
  font-family:ui-monospace,"Cascadia Mono",LockerStationSans,monospace;
  font-size:clamp(33px,7.8vw,55px);
  font-weight:750;
  letter-spacing:.13em;
  margin-top:6px;
}

.pill {
  font-size:11px;
  padding:4px 10px;
  background:#e8eee7;
  color:#4c6357;
  white-space:nowrap;
}

.pill.free,.pill.active {
  background:#e0efdc;
  color:#285238;
}

.pill.review,.pill.correction,.pill.clock {
  background:#fff0ce;
  color:#70511a;
}

.pill.payment {
  background:#e3eeef;
  color:#34545c;
}

.pill.expired {
  background:#f6e6df;
  color:#754934;
}

.stats,.deck {
  display:grid;
  grid-template-columns:repeat(3,minmax(0,1fr));
  gap:12px;
}

.stats {
  margin-bottom:17px;
}

.stat {
  background:#eaf0e5;
  border:1px solid #d5dfce;
  border-radius:14px;
  padding:13px 18px;
}

.stat b {
  display:block;
  font-size:30px;
  line-height:1.15;
  letter-spacing:-.07em;
}

.stat span {
  font-size:12px;
  color:var(--sub);
}

.slotid {
  font-size:clamp(34px,5vw,51px);
  font-weight:720;
  letter-spacing:-.075em;
}

.deck .card {
  padding:20px;
}

.latch {
  font-weight:700;
}

.on {
  color:#317745;
}

.desk {
  display:grid;
  grid-template-columns:minmax(0,1.45fr) minmax(250px,.85fr);
  align-items:start;
  gap:16px;
}

.stack {
  display:grid;
  gap:12px;
}

.reviewitem {
  border-top:1px solid var(--line);
  padding-top:16px;
  margin-top:16px;
}

.reviewitem:first-child {
  border:0;
  margin-top:0;
}

.break {
  overflow-wrap:anywhere;
}

.emptystate {
  padding:17px 0;
  color:var(--sub);
}

details summary {
  cursor:pointer;
  color:var(--deep);
  font-weight:700;
}

.tagline {
  color:#607568;
  font-size:12px;
  margin-top:6px;
}

.toast {
  position:fixed;
  z-index:20;
  left:50%;
  transform:translateX(-50%);
  bottom:18px;
  background:#163730;
  color:white;
  box-shadow:0 4px 24px #14372d44;
  padding:12px 18px;
  border-radius:12px;
  max-width:min(90vw,600px);
  width:max-content;
  font-size:14px;
}

.toast.bad {
  background:#713b2a;
}

.footer {
  display:flex;
  gap:8px;
  align-items:center;
  color:#55685e;
  font-size:12px;
  padding:20px 0 25px;
  margin-top:18px;
  border-top:1px solid var(--line);
}

.footmark {
  width:9px;
  height:9px;
  background:#96b26f;
  border-radius:2px;
}

.footlast {
  margin-left:auto;
}

.loading {
  padding:70px 8px;
}

.loading h1 {
  font-size:36px;
  margin:14px 0;
}

.loading p {
  color:var(--sub);
}

.loader {
  display:inline-block;
  border:3px solid #d4e1d3;
  border-top-color:#366d50;
  border-radius:50%;
  width:25px;
  height:25px;
  animation:spin 1s linear infinite;
}

.sr {
  width:1px;
  height:1px;
  position:absolute;
  overflow:hidden;
  clip-path:inset(50%);
}

@keyframes spin {
  to {
    transform:rotate(360deg);
  }

}

@media(max-width:790px) {
  .wrap {
    width:min(100% - 32px,1120px);
  }

  .top {
    gap:10px;
    grid-template-columns:auto 1fr auto;
  }

  .top nav {
    justify-self:center;
  }

  .top nav a {
    padding:7px 10px;
  }

  .hero {
    gap:12px;
    padding:27px;
    grid-template-columns:1fr .95fr;
  }

  .door {
    min-height:144px;
  }

  .workspace,.desk {
    grid-template-columns:minmax(0,1.24fr) minmax(220px,.92fr);
  }

  .deck {
    gap:8px;
  }

  .deck .card {
    padding:13px;
  }

  .deck .headrow {
    display:block;
  }

  .deck .headrow .pill {
    margin-top:7px;
  }

}

@media(max-width:645px) {
  .top {
    grid-template-columns:1fr auto;
    padding:12px 0 9px;
    row-gap:10px;
  }

  .top nav {
    grid-column:1/-1;
    grid-row:2;
    width:100%;
    justify-content:space-between;
  }

  .top nav a {
    flex:1;
    text-align:center;
  }

  .linkstate {
    grid-column:2;
    grid-row:1;
  }

  .brand b {
    font-size:22px;
  }

  .mark {
    width:32px;
    height:32px;
    padding:6px;
  }

  .wrap {
    width:calc(100% - 26px);
  }

  main.wrap {
    padding-top:15px;
  }

  .hero {
    grid-template-columns:1fr;
    padding:23px 20px 19px;
    gap:16px;
    border-radius:19px;
  }

  .hero h1 {
    max-width:none;
    font-size:clamp(36px,8.8vw,49px);
  }

  .hero p {
    margin:9px 0;
    max-width:52ch;
    font-size:14px;
  }

  .hero .eyebrow {
    margin-bottom:8px;
  }

  .hero .availability {
    font-size:11px;
  }

  .rack {
    width:min(100%,310px);
    transform:perspective(800px) rotateY(-5deg);
    box-shadow:6px 6px 0 #102e29,7px 13px 17px #061c1855;
  }

  .door {
    min-height:106px;
    padding:8px 10px;
  }

  .door strong {
    margin-top:5px;
    font-size:26px;
  }

  .rackarea {
    gap:4px;
  }

  .rackcaption {
    margin-top:3px;
  }

  .workspace,.desk {
    grid-template-columns:1fr;
    gap:12px;
  }

  .workspace {
    margin-top:12px;
  }

  .card {
    border-radius:17px;
  }

  .pagehead {
    padding:10px 2px 16px;
  }

  .stats {
    gap:6px;
  }

  .stat {
    padding:10px;
  }

  .stat b {
    font-size:25px;
  }

  .stat span {
    font-size:11px;
  }

  .deck {
    grid-template-columns:1fr;
  }

  .deck .headrow {
    display:flex;
  }

  .deck .headrow .pill {
    margin:0;
  }

  .steps {
    gap:5px;
  }

  .steps li+li:before {
    width:10px;
  }

  .eyebrow {
    margin-bottom:9px;
  }

  .footer {
    margin-top:10px;
  }

  .toast {
    bottom:10px;
  }

  .checkout {
    margin-top:0;
  }

}

@media(prefers-reduced-motion:reduce) {
  *,*:before,*:after {
    animation-duration:.01ms!important;
    transition-duration:.01ms!important;
  }

}

)LLCSS";
