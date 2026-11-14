/* Native Windows CE file operations for the PC maintenance worker. */
#ifndef AZPC_CE_FILES_H
#define AZPC_CE_FILES_H
#include <stdint.h>
typedef void* AZPC_H;
enum {AZPC_OK,AZPC_INVALID,AZPC_IO,AZPC_EXISTS,AZPC_BUSY,AZPC_LIMIT};
typedef struct {uint32_t attributes,size_high,size_low;uint16_t name[260];} AZPC_ENTRY;
typedef struct {uint32_t count,more;AZPC_ENTRY entries[32];} AZPC_LIST;
typedef struct {AZPC_H file,find;uint32_t os_error,upload,token;uint64_t expected,written;uint16_t final[260],temporary[260];} AZPC_FILES;
/* Single worker, initially zeroed context. Paths are NUL-terminated UTF-16 CE
 * absolute local paths, <=239 units, without dot components/wildcards/UNC or
 * device-colon syntax. All accessible mounted volumes can be enumerated.
 * Inputs/outputs must not overlap context; caller retains storage through close.
 * No network/auth implementation is implied by this filesystem backend. */
uint32_t azpc_path_valid(const uint16_t*);
uint32_t azpc_files_list(AZPC_FILES*,const uint16_t*,uint32_t skip,AZPC_LIST*);
uint32_t azpc_files_read(AZPC_FILES*,const uint16_t*,uint64_t offset,uint8_t*out,uint32_t capacity,uint32_t*bytes);
/* New-file uploads use CREATE_NEW staging, sequential chunks and exact size.
 * Commit flushes/closes then renames. Existing destination is never deleted.
 * Replacement/overwrite semantics must be supplied separately by the UI.
 * Tokens are caller-owned nonzero session/job IDs. No raw volume/device IO. */
uint32_t azpc_upload_begin(AZPC_FILES*,const uint16_t*,uint64_t expected,uint32_t token);
uint32_t azpc_upload_write(AZPC_FILES*,uint32_t token,const uint8_t*,uint32_t bytes);
uint32_t azpc_upload_commit(AZPC_FILES*,uint32_t token);
/* Abort/retire: close handles, then remove only the owned staging file.
 * Failed close/delete retains ownership and returns IO; do not free/reuse the
 * context until a later close succeeds. There is no forced-thread termination. */
uint32_t azpc_files_close(AZPC_FILES*);
#endif
