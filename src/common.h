#ifndef NOMINMAX
#define NOMINMAX
#endif
#pragma once
#include <windows.h>
#include <atomic>
#include "studioDot.h"
#include <cmath>
#include <string>
#include <algorithm>
#include <cstdio>
#include "kissfft/kiss_fft.h"

constexpr int State=56436,H=480,N=960,Look=1;
#ifdef MICFLOW_STUDIO
constexpr int Ahead=16,Delay=1440;
#else
constexpr int Ahead=32,Delay=2304;
#endif

static HMODULE self;

#include "controls.h"
