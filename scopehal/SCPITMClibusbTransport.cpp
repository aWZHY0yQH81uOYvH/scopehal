/***********************************************************************************************************************
*                                                                                                                      *
* libscopehal                                                                                                          *
*                                                                                                                      *
* Copyright (c) 2012-2024 Andrew D. Zonenberg and contributors                                                         *
* All rights reserved.                                                                                                 *
*                                                                                                                      *
* Redistribution and use in source and binary forms, with or without modification, are permitted provided that the     *
* following conditions are met:                                                                                        *
*                                                                                                                      *
*    * Redistributions of source code must retain the above copyright notice, this list of conditions, and the         *
*      following disclaimer.                                                                                           *
*                                                                                                                      *
*    * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the       *
*      following disclaimer in the documentation and/or other materials provided with the distribution.                *
*                                                                                                                      *
*    * Neither the name of the author nor the names of any contributors may be used to endorse or promote products     *
*      derived from this software without specific prior written permission.                                           *
*                                                                                                                      *
* THIS SOFTWARE IS PROVIDED BY THE AUTHORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED   *
* TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL *
* THE AUTHORS BE HELD LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES        *
* (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR       *
* BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT *
* (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE       *
* POSSIBILITY OF SUCH DAMAGE.                                                                                          *
*                                                                                                                      *
***********************************************************************************************************************/

/**
	@file
	@author Andrew D. Zonenberg
	@brief Implementation of SCPITMClibusbTransport
	@ingroup transports
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#include <libusb.h>

#include "scopehal.h"
#include "libsigrok-scpi.h"
#include "libsigrok-internal.h"

extern const struct sr_scpi_dev_inst scpi_usbtmc_libusb_dev;
#define tmc scpi_usbtmc_libusb_dev

struct sr_context *SCPITMClibusbTransport::sr_ctx;
struct drv_context *SCPITMClibusbTransport::drv_ctx;

using namespace std;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Construction / destruction

SCPITMClibusbTransport::SCPITMClibusbTransport(const string& args)
	: m_inst(nullptr)
	, m_devicePath(args)
	, m_start_read(true)
{
	// Initialize global sigrok stuff if it hasn't been already
	if(!drv_ctx) {
		if(!sr_ctx) {
			sr_ctx = new sr_context;
			memset(sr_ctx, 0, sizeof(struct sr_context));
			if(libusb_init_context(&sr_ctx->libusb_ctx, nullptr, 0)) {
				LogError("Failed to init libusb\n");
				delete sr_ctx;
				sr_ctx = nullptr;
			}
		}

		drv_ctx = new drv_context;
		memset(drv_ctx, 0, sizeof(struct drv_context));
		drv_ctx->sr_ctx = sr_ctx;
	}

	LogDebug("Connecting to SCPI oscilloscope over USBTMC through %s\n", m_devicePath.c_str());

	// Instantiate new driver
	m_inst = new char[tmc.priv_size];
	memset(m_inst, 0, sizeof(tmc.priv_size));
	char *p1 = nullptr, *p2;
	p2 = new char[args.length() + 1];
	strcpy(p2, args.data());
	char *params[] = {
		p1, p2
	};

	int err = tmc.dev_inst_new(m_inst, drv_ctx, nullptr, params, nullptr);

	delete[] p2;

	if(err != SR_OK) {
		LogError("Couldn't create USBTMC driver instance using args: %s\n", args.c_str());
		delete[] m_inst;
		m_inst = nullptr;
		return;
	}

	// Connect
	sr_scpi_dev_inst inst = {.priv = m_inst};
	err = tmc.open(&inst);

	if(err != SR_OK) {
		LogError("Couldn't open USBTMC device using args: %s\n", args.c_str());
		delete[] m_inst;
		m_inst = nullptr;
		return;
	}
}

SCPITMClibusbTransport::~SCPITMClibusbTransport()
{
	if(IsConnected()) {
		sr_scpi_dev_inst inst = {.priv = m_inst};
		tmc.close(&inst);
		tmc.free(m_inst);
		delete[] m_inst;
	}
}

bool SCPITMClibusbTransport::IsConnected()
{
	return m_inst;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Actual transport code

string SCPITMClibusbTransport::GetTransportName()
{
	return "usbtmc-libusb";
}

string SCPITMClibusbTransport::GetConnectionString()
{
	return m_devicePath;
}

bool SCPITMClibusbTransport::SendCommand(const string& cmd)
{
	if(!IsConnected())
		return false;

	LogTrace("Sending %s\n", cmd.c_str());

	int result = tmc.send(m_inst, cmd.c_str());

	m_start_read = true;

	return result == SR_OK;
}

string SCPITMClibusbTransport::ReadReply(bool endOnSemicolon, [[maybe_unused]] function<void(float)> progress)
{
	string ret;

	if(!IsConnected())
		return ret;

	char tmp[1024];
	size_t len = ReadRawData(1024, (unsigned char*)tmp);
	char *npos = (char*)memchr(tmp, '\n', len);
	char *cpos = (char*)memchr(tmp, ';', len);

	if(cpos && endOnSemicolon)
		ret = string(tmp, cpos - tmp);
	else if(npos)
		ret = string(tmp, npos - tmp);
	else
		ret = string(tmp, len);

	LogTrace("Got %s\n", ret.c_str());
	return ret;
}

void SCPITMClibusbTransport::SendRawData(size_t len, const unsigned char* buf)
{
	if(tmc.write_data(m_inst, (const char*)buf, len) != SR_OK)
		LogError("SendRawData: write error\n");
}

size_t SCPITMClibusbTransport::ReadRawData(size_t target_len, unsigned char* buf, std::function<void(float)> progress)
{
	if(!IsConnected())
		return 0;
	
	// Start a new read after something has been sent to the device
	if(m_start_read && tmc.read_begin(m_inst) != SR_OK) {	
		LogError("ReadRawData: failed to begin read\n");
		return 0;
	}

	m_start_read = false;

	// Read multiple packets until done
	size_t read_len = 0;
	while(!tmc.read_complete(m_inst) && read_len < target_len) {

		int bytes_read = tmc.read_data(m_inst, (char*)buf, target_len - read_len);
		if(bytes_read < 0) {
			LogError("ReadRawData: read error\n");
			return 0;
		}

		buf += bytes_read;
		read_len += bytes_read;

		if(progress)
			progress((float)read_len / target_len);
	}

	return read_len;
}

bool SCPITMClibusbTransport::IsCommandBatchingSupported()
{
	return false;
}

void SCPITMClibusbTransport::FlushRXBuffer(void)
{
	m_start_read = true;
}
