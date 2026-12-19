#pragma once
#include <Arduino.h>
static const char WEB_PAGE[] PROGMEM = R"LLHTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#123634">
<title>LockerLab | Locker station</title>
<link rel="icon" href="data:,">
<link rel="stylesheet" href="/font.css">
<link rel="stylesheet" href="/station.css">
<script src="/station.js" defer></script>
</head>
<body>
<a class="skip" href="#main">Skip to content</a>
<header class="bar"><div class="wrap top">
  <a href="/" class="brand" aria-label="LockerLab home"><span class="mark" aria-hidden="true"><i></i><i></i><i></i></span><b>Locker<span>Lab</span></b></a>
  <nav aria-label="Station pages"><a href="/" data-view="user">Rent &amp; unlock</a><a href="/dashboard" data-view="dash">Dashboard</a><a href="/admin/" data-view="admin">Admin</a></nav>
  <span id="online" class="linkstate" role="status">Connecting</span>
</div></header>
<main id="main" class="wrap" tabindex="-1">
<div id="warning" class="banner" role="alert" hidden></div>
<div id="app" aria-busy="true"><section class="loading"><span class="loader" aria-hidden="true"></span><h1>Connecting to the station</h1><p>Keep this device on LockerLab Wi-Fi.</p></section></div>
<noscript><p class="banner">Enable JavaScript in your browser to reserve a locker and receive your code.</p></noscript>
</main>
<footer class="wrap footer"><span class="footmark" aria-hidden="true"></span><span>LockerLab</span><span class="footlast">Local station &nbsp;·&nbsp; ESP32-S3</span></footer>
<div id="notice" class="toast" role="status" aria-live="polite" hidden></div>
</body></html>)LLHTML";
