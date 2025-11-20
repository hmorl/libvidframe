package vidframe

import "core:c"

when ODIN_OS == .Windows {
	foreign import lib "lib/vidframe.lib"
} else {
	foreign import lib "lib/libvidframe.a"
}

_ :: c

V_Ctx :: distinct rawptr

Video_Context :: struct {
	duration:           f64,
	width:              c.int,
	height:             c.int,
	video_stream_index: c.int,
	// Internal state
	format_ctx:         rawptr,
	codec_ctx:          rawptr,
	video_stream:       rawptr,
	frame:              rawptr,
	sw_frame:           rawptr,
	packet:             rawptr,
	sws_ctx:            rawptr,
	hw_device_ctx:      rawptr,
	hw_pix_fmt:         c.int,
	src_pix_fmt:        c.int,
}

Video_Frame :: struct {
	data:      ^u8, // RGB24 pixel data (width * height * 3 bytes)
	width:     c.int,
	height:    c.int,
	timestamp: f64,
}

Result :: enum c.int {
	SUCCESS                   = 0,
	ERROR_FILE_NOT_FOUND      = -1,
	ERROR_INVALID_FORMAT      = -2,
	ERROR_NO_VIDEO_STREAM     = -3,
	ERROR_CODEC_NOT_SUPPORTED = -4,
	ERROR_ALLOCATION_FAILED   = -5,
	ERROR_SEEK_FAILED         = -6,
	ERROR_DECODE_FAILED       = -7,
	ERROR_INVALID_PARAMETER   = -8,
	ERROR_EOF                 = -9,
}

@(default_calling_convention = "c", link_prefix = "vf_")
foreign lib {
	open :: proc(ctx: ^Video_Context, filepath: cstring) -> Result ---
	close :: proc(ctx: ^Video_Context) ---

	create_frame :: proc(ctx: ^Video_Context) -> ^Video_Frame ---
	destroy_frame :: proc(frame: ^Video_Frame) ---

	read_next_frame :: proc(ctx: ^Video_Context, frame: ^Video_Frame) -> Result ---
	seek_frame :: proc(ctx: ^Video_Context, seconds: f64) -> Result ---

	get_duration :: proc(ctx: ^Video_Context) -> f64 ---
	get_width :: proc(ctx: ^Video_Context) -> c.int ---
	get_height :: proc(ctx: ^Video_Context) -> c.int ---

	get_result_string :: proc(result: Result) -> cstring ---
}
