// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


#include "vncdesktopthread.h"
#include "vncOSVersion.h"
#include "uvncUiAccess.h"
#include "SettingsManager.h"
#include <algorithm>

bool g_DesktopThread_running;
bool PreConnect = false;

inline bool
ClipRect(int *x, int *y, int *w, int *h,
	    int cx, int cy, int cw, int ch) {
  if (*x < cx) {
    *w -= (cx-*x);
    *x = cx;
  }
  if (*y < cy) {
    *h -= (cy-*y);
    *y = cy;
  }
  if (*x+*w > cx+cw) {
    *w = (cx+cw)-*x;
  }
  if (*y+*h > cy+ch) {
    *h = (cy+ch)-*y;
  }
  return (*w>0) && (*h>0);
}

BOOL
vncDesktopThread::Init(vncDesktop *desktop, vncServer *server)
{
	// Save the server pointer
	framecounter = 0;
	m_exact_check_pending = false;
	m_server = server;
	m_desktop = desktop;
	m_returnset = FALSE;
	m_returnsig = new omni_condition(&m_returnLock);
	// Start the thread
	start_undetached();
	// Wait for the thread to let us know if it failed to init
	{	omni_mutex_lock l(m_returnLock,71);

		while (!m_returnset)
		{
			m_returnsig->wait();
		}
	}
	if (m_return!=0) 
    {
        g_DesktopThread_running=false;
    }
	return m_return;
}

void
vncDesktopThread::ReturnVal(DWORD result)
{
	omni_mutex_lock l(m_returnLock,72);
	m_returnset = TRUE;
	m_return = result;
	m_returnsig->signal();
}

static int old_inputDesktopSelected;
bool vncDesktopThread::handle_display_change(rfb::Region2D& rgncache, rfb::SimpleUpdateTracker& clipped_updates, rfb::ClippedUpdateTracker& updates)
{
	int inputDesktopSelected = desktopSelector::InputDesktopSelected();
	if (inputDesktopSelected == 2) {
		m_desktop->m_buffer.WriteMessageOnScreen("UltraVVNC running as application doesn't \nhave permission to acces \nUAC protected windows.\n\nScreen is locked until the remote user \nunlock this window");
		rfb::Rect rect;
		rect.tl = rfb::Point(0,0);
		rect.br = rfb::Point(300,120);
		rgncache.assign_union(rect);
	}
	else if (inputDesktopSelected == 1) {
		if (old_inputDesktopSelected == 2)
			m_desktop->m_displaychanged = true;
	}
	old_inputDesktopSelected = inputDesktopSelected;

    //vnclog.Print(LL_INTINFO, VNCLOG("desktop MM %i IsMM %i CurMon %d\n"), m_desktop->requested_all_monitor, m_desktop->m_buffer.IsAllMonitors(), m_desktop->m_current_monitor);
		
	if (m_desktop->m_displaychanged ||									
		desktopSelector::InputDesktopSelected()==0 ||							//handle logon and screensaver desktops
			m_desktop->requested_all_monitor!=m_desktop->m_buffer.IsAllMonitors() ||		//monitor change request
			m_desktop->m_old_monitor != m_desktop->m_current_monitor
			){
		// We need to wait until viewer has send if he support Size changes
		if (!m_server->All_clients_initialalized()) {
					Sleep(30);
					vnclog.Print(LL_INTERR, VNCLOG("Wait for viewer init \n"));
		}
		//logging
		if (m_desktop->m_displaychanged)								
			vnclog.Print(LL_INTERR, VNCLOG("++++Screensize changed \n"));
		if (m_desktop->requested_all_monitor!=m_desktop->m_buffer.IsAllMonitors()) 
			vnclog.Print(LL_INTERR, VNCLOG("desktop switch %i %i \n"),m_desktop->requested_all_monitor,m_desktop->m_buffer.IsAllMonitors());
		if (!m_server->IsThereFileTransBusy(!settings->getFTUserImpersonation()))
			if (desktopSelector::InputDesktopSelected()==0)
				vnclog.Print(LL_INTERR, VNCLOG("++++InputDesktopSelected \n"));
				
		BOOL monitor_changed=false;
		rfbServerInitMsg oldscrinfo;
		//*******************************************************
		// Lock Buffers from here
		//*******************************************************
		{
			if (XRichCursorEnabled) m_server->UpdateCursorShape();
			/// We lock all buffers,,and also back the client thread update mechanism
			omni_mutex_lock l(m_desktop->m_update_lock,273);
			// We remove all queue updates from the tracker
			m_server->Clear_Update_Tracker();
			// Also clear the current updates
			rgncache.clear();
			// Also clear the copy_rect updates
			clipped_updates.clear();
			// TESTTESTTEST
			// Are all updates cleared....old updates could generate bounding errors
			// any other queues to clear? Yep cursor positions
			m_desktop->m_cursorpos.tl.x=0;
			m_desktop->m_cursorpos.tl.y=0;
			m_desktop->m_cursorpos.br.x=0;
			m_desktop->m_cursorpos.br.y=0;
			//keep a copy of the old screen size, so we can check for changes later on
			oldscrinfo = m_desktop->m_scrinfo;
						
			if (m_desktop->requested_all_monitor!=m_desktop->m_buffer.IsAllMonitors()) {
				m_desktop->Checkmonitors();
				m_desktop->requested_all_monitor=m_desktop->m_buffer.IsAllMonitors();

				bool orig_monitor=m_desktop->show_all_monitors;	
				m_desktop->show_all_monitors = true;
				if (m_desktop->requested_all_monitor && m_desktop->nr_monitors>1) 
					m_desktop->show_all_monitors = true;
				else 
					m_desktop->show_all_monitors = false;							
				if ( orig_monitor!=m_desktop->show_all_monitors) {
						monitor_changed = true;
						m_desktop->m_old_monitor = m_desktop->m_current_monitor;
				}
			}
			// JnZn558
			else {
				if (m_desktop->m_old_monitor != m_desktop->m_current_monitor) {
					monitor_changed = true;
					m_desktop->m_old_monitor = m_desktop->m_current_monitor;
				}
			}

				BOOL clients_support_resize = m_server->AnyClientSupportsResize();

				//*******************************************************
				// Reinitialize buffers,color, etc
				//*******************************************************
				if (!m_server->IsThereFileTransBusy(!settings->getFTUserImpersonation()))
					if (desktopSelector::InputDesktopSelected()==0 || m_desktop->m_displaychanged ||
						(monitor_changed && clients_support_resize)) {
						// Restart the bitmap and sink state
						vnclog.Print(LL_INTERR, VNCLOG("m_desktop->Shutdown"));
						monitor_changed=false;
						if (!m_desktop->Shutdown()) {
							vnclog.Print(LL_INTERR, VNCLOG("Shutdown KillAuthClients\n"));
							m_server->KillAuthClients();
							return false;
						}					
                        Sleep(1000);
						vnclog.Print(LL_INTERR, VNCLOG("m_desktop->Startup"));
						if (m_desktop->Startup() != 0) {
							vnclog.Print(LL_INTERR, VNCLOG("Startup KillAuthClients\n"));
							m_server->KillAuthClients();
							SetEvent(m_desktop->restart_event);
							return false;
						}

						m_server->SetScreenOffset(m_desktop->m_ScreenOffsetx, m_desktop->m_ScreenOffsety, m_desktop->nr_monitors == 1);

					}
					//*******************************************************
					// end reinit
					//*******************************************************

					if ((m_desktop->m_scrinfo.framebufferWidth != oldscrinfo.framebufferWidth) ||
							(m_desktop->m_scrinfo.framebufferHeight != oldscrinfo.framebufferHeight)) {
						m_desktop->m_screensize_changed = true;
						vnclog.Print(LL_INTINFO, VNCLOG("SCR: new screen format %dx%dx%d\n"),
								m_desktop->m_scrinfo.framebufferWidth,
								m_desktop->m_scrinfo.framebufferHeight,
								m_desktop->m_scrinfo.format.bitsPerPixel);
					}

					m_desktop->m_displaychanged = FALSE;
					//****************************************************************************
					//************* SCREEN SIZE CHANGED 
					//****************************************************************************

					if (m_desktop->m_screensize_changed) {
							vnclog.Print(LL_INTERR, VNCLOG("Size changed\n"));
							POINT CursorPos;
							GetCursorPos(&CursorPos);
							CursorPos.x -= m_desktop->m_ScreenOffsetx;
							CursorPos.y -= m_desktop->m_ScreenOffsety;
							m_desktop->m_cursorpos.tl = CursorPos;
							m_desktop->m_cursorpos.br = rfb::Point(GetSystemMetrics(SM_CXCURSOR),
							GetSystemMetrics(SM_CYCURSOR)).translate(CursorPos);
							m_server->SetBufferOffset(m_desktop->m_SWOffsetx,m_desktop->m_SWOffsety);
							// Adjust the UpdateTracker clip region
							updates.set_clip_region(m_desktop->m_Cliprect);
							m_desktop->m_buffer.ClearCache();
                            monitor_changed = true;
						}

					InvalidateRect(NULL,NULL,TRUE);
					rgncache.assign_union(rfb::Region2D(m_desktop->m_Cliprect));
					
					if (memcmp(&m_desktop->m_scrinfo.format, &oldscrinfo.format, sizeof(rfbPixelFormat)) != 0)
						{
							vnclog.Print(LL_INTERR, VNCLOG("Format changed\n"));
							m_server->UpdatePalette(false); // changed no lock ok
							// UpdateLocalFormat without updatelock can cause stuck in m_signal->wait(), because not returning from mutex->lock()
							// the synchonisation of EnableUpdates(TRUE|FALSE) does not work without getting the UpdateLock.
							// This is a weakness in the VNC Server implementation
							// We had the problem on Windows XP, running in a virtual machine of Windows 7 VirtualBox.
							m_server->UpdateLocalFormat(true); // Must have the update lock
						}

					if (m_desktop->m_screensize_changed)
						{
							m_desktop->m_screensize_changed = false;
							monitor_changed = false;
								const monitor& current = m_desktop->mymonitor[m_desktop->m_current_monitor];
								m_desktop->m_ScreenOffsetx = current.offsetx;
								m_desktop->m_ScreenOffsety = current.offsety;
							if (clients_support_resize)
									m_server->SetNewSWSize(current.Width, current.Height, monitor_changed);//changed no lock ok
							m_server->SetScreenOffset(m_desktop->m_ScreenOffsetx, m_desktop->m_ScreenOffsety, m_desktop->nr_monitors == 1);// no lock ok							
						}
			}// end lock
	}

	return true;
}

void vncDesktopThread::do_polling(rfb::Region2D& rgncache, int& fullpollcounter, bool cursormoved)
{
	m_desktop->m_buffer.SetAccuracy(8);
	if (cursormoved)
		m_desktop->idle_counter = 0;

	rfb::Rect rect = m_desktop->GetSize();
	capture = desktopSelector::InputDesktopSelected() != 2;
	if (capture && m_desktop->FastDetectChanges(rgncache, rect, 0, true))
		capture = false;

	if (++fullpollcounter > 20) {
		rgncache.assign_union(m_desktop->m_Cliprect);
		fullpollcounter = 0;
	}

	if (VNC_OSVersion::getInstance()->OS_WINPE) {
		DWORD now = GetTimeFunction();
		if (now - m_lLastUpdate > 5000) {
			m_lLastUpdate = now;
			VNC_OSVersion::getInstance()->removeAlpha();
		}
	}
}


DWORD WINAPI ThreadCheckCursorUpdates(LPVOID lpParam)
{
	vncDesktopThread *dt = (vncDesktopThread *)lpParam;
	POINT cursorpos;
	HCURSOR lastcursor = NULL;
	while (dt->looping)
	{
		bool wake = GetCursorPos(&cursorpos) && ((cursorpos.x != dt->oldcursorpos.x) || (cursorpos.y != dt->oldcursorpos.y));
		// An application can change the cursor shape a moment after the pointer
		// stopped (e.g. Excel's move cursor at a cell border). Wake the desktop
		// thread on a new cursor handle too, so the shape change is sent without
		// waiting for the next screen change, pointer move or wait timeout.
		CURSORINFO ci;
		ci.cbSize = sizeof(ci);
		if (GetCursorInfo(&ci) && ci.hCursor != NULL && ci.hCursor != lastcursor) {
			if (lastcursor != NULL)
				wake = true;
			lastcursor = ci.hCursor;
		}
		if (wake)
			SetEvent(dt->m_desktop->trigger_events[vncDesktop::UpdateEvent]);
		Sleep(50);
	}
	return 0;
}



void *
vncDesktopThread::run_undetached(void *arg)
{		
	//*******************************************************
	// INIT
	//*******************************************************
	capture=true;
	// Save the thread's "home" desktop, under NT (no effect under 9x)
	m_desktop->m_home_desktop = GetThreadDesktop(GetCurrentThreadId());
	// Attempt to initialise and return success or failure
	m_desktop->KillScreenSaver();
	keybd_uni_event(VK_CONTROL, 0, 0, 0);
    keybd_uni_event(VK_CONTROL, 0, KEYEVENTF_KEYUP, 0);
	Sleep(500); //Give screen some time to kill screensaver
    DWORD startup_error;
	if ((startup_error = m_desktop->Startup()) != 0) {
		desktopSelector::SelectHDESK(m_desktop->m_home_desktop);
		if (m_desktop->m_input_desktop)
			CloseDesktop(m_desktop->m_input_desktop);
		ReturnVal(startup_error);
		return NULL;
	}
	// Succeeded to initialise ok
	ReturnVal(0);	

	initialupdate=false;	

	// All changes in the state of the display are stored in a local
	// UpdateTracker object, and are flushed to the vncServer whenever
	// client updates are about to be triggered
	rfb::SimpleUpdateTracker clipped_updates;
	rfb::ClippedUpdateTracker updates(clipped_updates, m_desktop->m_Cliprect);
	clipped_updates.enable_copyrect(true);
	rfb::Region2D rgncache;


	// Incoming update messages are collated into a single region cache
	// The region cache areas are checked for changes before an update
	// is triggered, and the changed areas are passed to the UpdateTracker
	rgncache = m_desktop->m_Cliprect;
	m_server->SetScreenOffset(m_desktop->m_ScreenOffsetx,m_desktop->m_ScreenOffsety,m_desktop->nr_monitors == 1);
	

	// The previous cursor position is stored, to allow us to erase the
	// old instance whenever it moves.	
	POINT tempcursorpos;
	GetCursorPos(&tempcursorpos);
	oldcursorpos = rfb::Point(tempcursorpos);
	//init vars
	m_desktop->m_displaychanged=false;

	int esc_counter = 0;
	while (!m_server->All_clients_initialalized())
	{
	Sleep(100);
	esc_counter++;
	if (esc_counter > 50) break;
	vnclog.Print(LL_INTERR, VNCLOG("Wait for viewer init \n"));
	}

	XRichCursorEnabled= (FALSE != m_desktop->m_server->IsXRichCursorEnabled());
	if (XRichCursorEnabled) m_server->UpdateCursorShape();

	InvalidateRect(NULL,NULL,TRUE);
	oldtick=GetTimeFunction();
	oldtick2=GetTimeFunction();
	int fullpollcounter=0;
	//*******************************************************
	// END INIT
	//*******************************************************
	// START PROCESSING DESKTOP MESSAGES
	/////////////////////
	/////////////////////
	// We use a dynmiac value based on cpu usage
    //DWORD MIN_UPDATE_INTERVAL=33;
	/////////////////////
	looping=true;
	SetEvent(m_desktop->restart_event);
	DWORD lastFullFrameTime = GetTimeFunction();
	
	rgncache.assign_union(rfb::Region2D(m_desktop->m_Cliprect));

	if (!PreConnect && !VNC_OSVersion::getInstance()->OS_WIN8 && !VNC_OSVersion::getInstance()->OS_WIN10)
		m_desktop->m_buffer.GrabRegion(rgncache, true);

	// We set a flag inside the desktop handler here, to indicate it's now safe
	// to handle clipboard messages
	m_desktop->SetClipboardActive(TRUE);

	m_desktop->PreventScreensaver(true);
	
	HANDLE ThreadHandleCheckCursorUpdates = CreateThread(NULL, 0, ThreadCheckCursorUpdates, this, 0, NULL);
	const DWORD waittime = 33;

	while (looping && !fShutdownOrdered)
	{		
		DWORD result;
	
		result=WaitForMultipleObjects(_countof(m_desktop->trigger_events), m_desktop->trigger_events, FALSE, waittime);
		{
			
			// We need to wait until restart is done
			// else wait_timeout goes in to looping while sink window is not ready
			// if no window could be started in 10 seconds something went wrong, close
			// desktop thread.
			DWORD status=WaitForSingleObject(m_desktop->restart_event,10000);
			if (status==WAIT_TIMEOUT) 
				looping = false;
			switch(result)
			{
				case WAIT_FAILED:
					looping = false;
				break;
				case WAIT_TIMEOUT:				
				case WAIT_OBJECT_0 + vncDesktop::UpdateEvent: {
					ResetEvent(m_desktop->trigger_events[vncDesktop::UpdateEvent]);
							{
/*#ifdef _DEBUG
						static DWORD sLastCopy3 = GetTickCount();
						DWORD now = GetTickCount();
						OutputDevMessage("WaitForMultipleObjects result . %d last call delta %4d ms", result, now - sLastCopy3);
						sLastCopy3 = now;
#endif*/
								// MaxCpu() == 100  PowerMode
							if (settings->getMaxCpu() != 100) {
								if ((fullpollcounter==10 || fullpollcounter==0 || fullpollcounter==5)) {
									cpuUsage = usage.GetUsage();
									int cpu_diff = (int)cpuUsage - (int)settings->getMaxCpu();
									if (cpu_diff > 0) {
										// Over target: step up proportionally (faster reaction, min 5ms)
										MIN_UPDATE_INTERVAL += (DWORD)std::max(5, cpu_diff / 2);
									} else {
										// Under target: step down slowly to avoid oscillation (min 5ms)
										DWORD step = (DWORD)std::max(5, (-cpu_diff) / 4);
										MIN_UPDATE_INTERVAL = (MIN_UPDATE_INTERVAL > step + MIN_UPDATE_INTERVAL_MIN)
											? MIN_UPDATE_INTERVAL - step : MIN_UPDATE_INTERVAL_MIN;
									}
									if (MIN_UPDATE_INTERVAL<MIN_UPDATE_INTERVAL_MIN) 
										MIN_UPDATE_INTERVAL=MIN_UPDATE_INTERVAL_MIN;
									if (MIN_UPDATE_INTERVAL>MIN_UPDATE_INTERVAL_MAX) 
										MIN_UPDATE_INTERVAL=MIN_UPDATE_INTERVAL_MAX;
								}
							}
							else
								MIN_UPDATE_INTERVAL = 25;

								// MAX 30fps
							newtick = GetTimeFunction();
							// Rate-limit timeouts while processing events immediately.
							if (result == WAIT_TIMEOUT && newtick - oldtick < MIN_UPDATE_INTERVAL) {
								Sleep(MIN_UPDATE_INTERVAL - (newtick - oldtick));
							}

								//*******************************************************
								// RESTART CAPTURE AFTER A DISPLAY CHANGE
								//*******************************************************
								if (!m_server->IsThereFileTransBusy(!settings->getFTUserImpersonation()) && (!handle_display_change(rgncache, clipped_updates, updates))) {
									//failed we need to quit thread
									looping = false;
									break;
								}
								//*******************************************************
								// END SCREEN DISPLAY HAS CHANGED
								//*******************************************************
							
								////////////////////////////////////////////////////////////////////////////////
								// END DYNAMIC CHANGES
								////////////////////////////////////////////////////////////////////////////////

								// CALCULATE CHANGES
								m_desktop->m_UltraEncoder_used = m_desktop->m_server->IsThereAUltraEncodingClient();
								m_desktop->m_Ultra2Encoder_used = m_desktop->m_server->IsThereAUltra2EncodingClient();

								omni_mutex_lock l(m_desktop->m_update_lock, 275);
								const bool updatewanted = m_desktop->m_server->UpdateWanted() || !initialupdate;
								if (updatewanted || m_exact_check_pending) {
									//omni_mutex_lock l(m_desktop->m_update_lock, 275);
									oldtick=newtick;
									bool cursormoved = false;
									POINT cursorpos;
									if (GetCursorPos(&cursorpos) && ((cursorpos.x != oldcursorpos.x) ||(cursorpos.y != oldcursorpos.y))) {
										cursormoved = TRUE;
										oldcursorpos = rfb::Point(cursorpos);
										m_desktop->m_server->UpdateMouse();
										if (MyGetCursorInfo) {
											MyCURSORINFO cinfo;
											cinfo.cbSize=sizeof(MyCURSORINFO);
											MyGetCursorInfo(&cinfo);
											m_desktop->m_hcursor = cinfo.hCursor;
										}
									}
									else if (MyGetCursorInfo) {
										// The pointer did not move, but the application may have
										// changed the cursor shape since the last pass (see
										// ThreadCheckCursorUpdates). Keep the last handle while
										// the cursor is hidden (NULL).
										MyCURSORINFO cinfo;
										cinfo.cbSize=sizeof(MyCURSORINFO);
										if (MyGetCursorInfo(&cinfo) && cinfo.hCursor != NULL)
											m_desktop->m_hcursor = cinfo.hCursor;
									}

									//****************************************************************************
									//************* Check for moved windows
									//****************************************************************************
									// Back removed, to many artifacts
									bool s_moved = m_desktop->CalcCopyRects(updates);
									do_polling(rgncache, fullpollcounter, cursormoved);

									// PROCESS THE MOUSE POINTER
									// Some of the hard work is done in clients, some here
									// This code fetches the desktop under the old pointer position
									// but the client is responsible for actually encoding and sending
									// it when required.
									// This code also renders the pointer and saves the rendered position
									// Clients include this when rendering updates.
									// The code is complicated in this way because we wish to avoid 
									// rendering parts of the screen the mouse moved through between
									// client updates, since in practice they will probably not have changed.
								
									if (cursormoved && !m_desktop->m_cursorpos.is_empty()) {
										// Cursor position seems to be outsite the bounding
										// When you make the screen smaller
										// add extra check
										rfb::Rect rect;
										int x = m_desktop->m_cursorpos.tl.x;
										int w = m_desktop->m_cursorpos.br.x-x;
										int y = m_desktop->m_cursorpos.tl.y;
										int h = m_desktop->m_cursorpos.br.y-y;
										if (ClipRect(&x, &y, &w, &h, m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.tl.y,
												m_desktop->m_bmrect.br.x+m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.br.y+m_desktop->m_bmrect.tl.y)) {
											rect.tl.x = x;
											rect.br.x = x+w;
											rect.tl.y = y;
											rect.br.y = y+h;
											rgncache.assign_union(rect);
										}
									}
									

									{
										// Prevent any clients from accessing the Buffer
										omni_mutex_lock ll(m_desktop->m_update_lock,276);
										
										// CHECK FOR COPYRECTS
										// This actually just checks where the Foreground window is
										// Back added, no need to stop polling during move
										if ((cpuUsage < settings->getMaxCpu()/2) && !s_moved)
											s_moved=m_desktop->CalcCopyRects(updates);
										
										// GRAB THE DISPLAY
										// Fetch data from the display to our display cache.
										// Update the scaled rects when using server side scaling
										if (PreConnect && m_desktop->m_server->IsEncoderSet())
											m_desktop->m_buffer.WriteMessageOnScreenPreConnect();
										else if (!PreConnect)
											m_desktop->m_buffer.GrabRegion(rgncache, capture);

										capture=true;
											
										XRichCursorEnabled = (FALSE != m_desktop->m_server->IsXRichCursorEnabled());

										if (XRichCursorEnabled) {
											if (m_desktop->m_hcursor != m_desktop->m_hOldcursor || m_desktop->m_buffer.IsShapeCleared()) {
												m_desktop->m_hOldcursor = m_desktop->m_hcursor;
												m_desktop->m_buffer.SetCursorPending(TRUE);
												m_desktop->m_buffer.GrabMouse();
												m_desktop->m_server->UpdateMouse();
												rfb::Rect rect;
												int x = m_desktop->m_cursorpos.tl.x;
												int w = m_desktop->m_cursorpos.br.x-x;
												int y = m_desktop->m_cursorpos.tl.y;
												int h = m_desktop->m_cursorpos.br.y-y;
												if (ClipRect(&x, &y, &w, &h, m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.tl.y,
												m_desktop->m_bmrect.br.x+m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.br.y+m_desktop->m_bmrect.tl.y)) {
													rect.tl.x = x;
													rect.br.x = x+w;
													rect.tl.y = y;
													rect.br.y = y+h;
													rgncache.assign_union(rect);
												}
												m_server->UpdateCursorShape();
											}
										}
										else {
											// Render the mouse
											m_desktop->m_buffer.GrabMouse();
											if (cursormoved) {
												// Inform clients that it has moved
												m_desktop->m_server->UpdateMouse();
												// Get the buffer to fetch the pointer bitmap
												if (!m_desktop->m_cursorpos.is_empty())	{
													rfb::Rect rect;
													int x = m_desktop->m_cursorpos.tl.x;
													int w = m_desktop->m_cursorpos.br.x-x;
													int y = m_desktop->m_cursorpos.tl.y;
													int h = m_desktop->m_cursorpos.br.y-y;
													if (ClipRect(&x, &y, &w, &h, m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.tl.y,
															m_desktop->m_bmrect.br.x+m_desktop->m_bmrect.tl.x, m_desktop->m_bmrect.br.y+m_desktop->m_bmrect.tl.y)) {
														rect.tl.x = x;
														rect.br.x = x+w;
														rect.tl.y = y;
														rect.br.y = y+h;
														rgncache.assign_union(rect);
													}
												}
											}
										}	
										
											
										// SCAN THE CHANGED REGION FOR ACTUAL CHANGES
										// Polling returns hints as to areas that may have changed.
										// We check the suggested areas, and just send the ones that
										// have actually changed.
										// Note that we deliberately don't check the copyrect destination
										// here, to reduce the overhead & the likelihood of corrupting the
										// backbuffer contents.
										rfb::Region2D checkrgn;
										rfb::Region2D changedrgn;
										rfb::Region2D cachedrgn;
											
										//Update the backbuffer for the copyrect region
										if (!clipped_updates.get_copied_region().is_empty()) {
											rfb::UpdateInfo update_info;
											rfb::RectVector::const_iterator i;
											clipped_updates.get_update(update_info);
											if (!update_info.copied.empty()) 
												for (i=update_info.copied.begin(); i!=update_info.copied.end(); i++) 						
													m_desktop->m_buffer.CopyRect(*i, update_info.copy_delta);
										}
										//Remove the copyrect region from the other updates																
										checkrgn = rgncache.subtract(clipped_updates.get_copied_region());	
										//make sure the copyrect is checked next update
										if (!clipped_updates.get_copied_region().is_empty() && (cpuUsage < settings->getMaxCpu()/2)) {

											rfb::UpdateInfo update_info;
											rfb::RectVector::const_iterator i;
											clipped_updates.get_update(update_info);
											if (!update_info.copied.empty())  {
												for (i=update_info.copied.begin(); i!=update_info.copied.end(); i++) {
													rfb::Rect rect;
													rect.br.x=i->br.x+4;
													rect.br.y=i->br.y+4;
													rect.tl.x=i->tl.x-4;
													rect.tl.y=i->tl.y-4;
													rgncache=rgncache.union_(rect);
													rfb::Rect src = rect.translate(update_info.copy_delta.negate());
													src = src.intersect(m_desktop->m_Cliprect);
													rgncache=rgncache.union_(src);
												}
											}
										}
										else
											rgncache = clipped_updates.get_copied_region();

										
										//Check all regions for changed and cached parts
										//This is very cpu intensive, only check once for all viewers
										//checkrgn = checkrgn.intersect(m_desktop->m_Cliprect);

										if (!checkrgn.is_empty()) {
											bool fullframe = false;
											if (m_desktop->m_Ultra2Encoder_used && updatewanted) {
												// Time-based full-frame: every 2s regardless of frame rate.
												// Previously frame-count-based (every 10 frames) which
												// caused CPU spikes at high fps and missed refreshes when throttled.
												DWORD nowFF = GetTimeFunction();
												if (nowFF - lastFullFrameTime >= 2000) {
													lastFullFrameTime = nowFF;
													checkrgn.assign_union(m_desktop->m_Cliprect);
													fullframe = true;
												}
											}

											// Force a full initial update so the viewer receives the entire
											// current frame, avoiding the multi-monitor "initial black screen"
											// where the first incremental update is empty.
											if (!initialupdate) {
												checkrgn.assign_union(m_desktop->m_Cliprect);
												fullframe = true;
											}

											if (m_exact_check_pending) {
												const int accuracy = m_desktop->m_buffer.GetAccuracy();
												m_desktop->m_buffer.SetAccuracy(1);
												m_desktop->m_buffer.CheckRegion(changedrgn,cachedrgn, checkrgn, fullframe);
												m_desktop->m_buffer.SetAccuracy(accuracy);
												// The CopyRect area was left out of this check and is checked next pass
												if (clipped_updates.get_copied_region().is_empty())
													m_exact_check_pending = false;
											}
											else
												m_desktop->m_buffer.CheckRegion(changedrgn,cachedrgn, checkrgn, fullframe);
										}

										m_server->initialCapture_done();
										if (!initialupdate) {
											m_server->InitialUpdate(true);
											initialupdate=true;
											m_desktop->m_old_monitor = m_desktop->m_old_monitor == MULTI_MON_ALL ? 1 : MULTI_MON_ALL;
										}
										updates.add_changed(changedrgn);
										updates.add_cached(cachedrgn);
												
										clipped_updates.get_update(m_server->GetUpdateTracker());
									}  // end mutex lock

									// Clear the update tracker and region cache an solid
									clipped_updates.clear();
									// screen blanking
									if (m_desktop->m_screen_in_powersave && !VNC_OSVersion::getInstance()->CaptureAlphaBlending()) {
										DWORD new_timer=GetTickCount();
										if ((new_timer-monitor_sleep_timer)>500) {
											SendMessage(m_desktop->m_hwnd,WM_SYSCOMMAND,SC_MONITORPOWER,(LPARAM)2);
											monitor_sleep_timer=new_timer;
										}
									}

					#ifdef AVILOG
									if (m_desktop->AviGen) m_desktop->AviGen->AddFrame((BYTE*)m_desktop->m_DIBbits);
					#endif
								}
							}
						}
					break;

				case WAIT_OBJECT_0 + vncDesktop::FullUpdateEvent:
					rgncache.assign_union(m_desktop->m_Cliprect);
					m_exact_check_pending = true;
					ResetEvent(m_desktop->trigger_events[vncDesktop::FullUpdateEvent]);
					break;
				case WAIT_OBJECT_0 + vncDesktop::QuitEvent:
					//break to close
					looping = false;
					ResetEvent(m_desktop->trigger_events[vncDesktop::QuitEvent]);
					break;
			}
		}
		
	}//while
	looping = false;
	m_server->KillAuthClients();

	if (ThreadHandleCheckCursorUpdates)
	{
		WaitForSingleObject( ThreadHandleCheckCursorUpdates, 5000 );
		CloseHandle(ThreadHandleCheckCursorUpdates);
		ThreadHandleCheckCursorUpdates = NULL;
	}
	
	m_desktop->SetClipboardActive(FALSE);
	
	// Release the client-requested input block.
    m_desktop->SetBlockInputState(false);
	m_desktop->PreventScreensaver(false);
	
	// Clear the shift modifier keys, now that there are no remote clients
	vncKeymap::ClearShiftKeys();
	
	// Switch back into our home desktop, under NT (no effect under 9x)
	//TAG14
	HWND mywin=FindWindow("blackscreen",NULL);
	if (mywin)
		SendMessage(mywin,WM_CLOSE, 0, 0);
	g_DesktopThread_running=false;
	m_desktop->Shutdown();
	return NULL;
}

void writeLog(char *sender, char *text)
{
#ifdef _DEBUG
	char mess[3000];
	SYSTEMTIME st;
	GetSystemTime(&st);       // get current time
	int len = sprintf_s(mess, "%04d-%02d-%02d %02d:%02d:%02d.%03d %40s %s\r\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, sender, text);

	OutputDebugString(mess);
#endif
}

void WriteLog(char* sender, char *format, ...)
{
	char temp[1000];
	va_list args;
	va_start(args, format);
	vsprintf_s(temp, format, args);
	va_end(args);
	writeLog(sender, temp);
}
