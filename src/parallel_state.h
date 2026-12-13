/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* State for parallel memory contents and in-progress write cycles. */
#ifndef CD_PARALLEL_STATE_H
#define CD_PARALLEL_STATE_H
/* Heap allocation is per instantiated part, never a full 512K array per node. */
typedef struct {
 unsigned char *data,*known,*image;
 unsigned capacity,image_bytes,identity,revision,cs_mask,address,file_used;
 unsigned char page[64],page_known[64],page_set[64],last_data;
 unsigned page_base,command;
 bool image_declared;
 bool seen,writing,loading,busy,protected_data,unlocked,toggle;
 double change[CD_LOGIC_INPUTS],write_start,address_start,ce_start,data_start;
 double hold_address,write_end,load_until,busy_until;
 unsigned latched_address;
} CdParallel;
#endif
