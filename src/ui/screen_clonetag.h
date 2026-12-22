// screen_clonetag.h — extracted from main.cpp

static int cloneTagCount = 1;

void enterCloneSource() {
  DBGLN("[STATE] -> CLONE_SOURCE");
  appState = S_CLONE_SOURCE;
  g_navTab = 1;
  showStatus("Clone Tag\nCLONE  Step 1/2\nPlace SOURCE tag\non reader");
}

void processCloneSource() {
  DBGLN("[CLONE] processCloneSource: waiting for source tag (15 s)...");
  unsigned long deadline = millis() + 15000;
  while (millis() < deadline) {
    httpServer.handleClient();
    if (touchPoll()) {
      enterReadTag();
      return;
    }
    if (rfidDetectAndReadTag(&sourceTag)) {
      DBGF("[CLONE] Source tag read: %s / %s  UID=%02X%02X%02X%02X\n",
           sourceTag.filamentType, sourceTag.detailedType,
           sourceTag.uid[0], sourceTag.uid[1],
           sourceTag.uid[2], sourceTag.uid[3]);
      ledSetTagColor(&sourceTag);
      if (sourceTag.tagSource == TAG_SRC_BAMBU) {
        tagToFlat(&sourceTag, dumpBuf);
      }
      // NTAG data already saved in ntagWriteBuf by reader

      int tagCount = pickWriteTagCount("Clone Tag");
      if (tagCount < 0) return;  // nav already handled
      if (tagCount == 0) { enterReadTag(); return; }
      cloneTagCount = tagCount;

      if (cloneTagCount > 1)
        showStatus2("Source read OK!", "Place TARGET 1 of 2");
      else
        showStatus2("Source read OK!", "Place TARGET card");
      delay(1500);
      ledSet(255, 165, 0);
      showStatus(cloneTagCount > 1 ? "Clone Tag\nCLONE  Step 2/2\nPlace TARGET 1 of 2\non reader"
                                   : "Clone Tag\nCLONE  Step 2/2\nPlace TARGET card\non reader");
      appState = S_CLONE_TARGET;
      return;
    }
    delay(18);
  }
  DBGLN("[CLONE] processCloneSource: timeout - no tag.");
  ledFlash(255, 0, 0, 2);
  showStatus("Clone Tag\nTimeout. No tag.");
  appState = S_WIFI_INFO;
}

void processCloneTarget() {
  DBGLN("[CLONE] processCloneTarget: waiting for target card (15 s)...");
  labelSetFromTag(&sourceTag);

  for (int ti = 0; ti < cloneTagCount; ti++) {
    if (cloneTagCount > 1 && ti == 1) {
      showStatus("Clone Tag\nTag 1 cloned!\nRemove tag 1\nPlace tag 2");
      delay(1000);
    }

    char waitMsg[96];
    if (cloneTagCount > 1)
      snprintf(waitMsg, sizeof(waitMsg), ti == 0
               ? "Clone Tag\nCLONE  Step 2/2\nPlace TARGET 1 of 2\non reader"
               : "Clone Tag\nCLONE  Step 2/2\nPlace TARGET 2 of 2\non reader");
    else
      snprintf(waitMsg, sizeof(waitMsg), "Clone Tag\nCLONE  Step 2/2\nPlace TARGET card\non reader");
    showStatus(waitMsg);

    unsigned long deadline = millis() + (ti == 0 ? 15000 : 20000);
    bool gotCard = false;
    bool writeOk = false;
    char cloneMsg[96] = "";

    while (millis() < deadline) {
      httpServer.handleClient();
      if (touchPoll()) {
        enterReadTag();
        return;
      }
      if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
        gotCard = true;
        DBGF("[CLONE] Target card UID: %02X %02X %02X %02X - starting write...\n",
             rfid.uid.uidByte[0], rfid.uid.uidByte[1],
             rfid.uid.uidByte[2], rfid.uid.uidByte[3]);
        writeWaitAfterDetect();
        ledSet(255, 255, 0);
        showStatus("Clone Tag\nWriting");

        if (sourceTag.tagSource != TAG_SRC_BAMBU && ntagWritePages > 0) {
          // NTAG clone (TigerTag, OpenSpool, OpenTag3D, SpoolEase, raw NTAG).
          // Twin TigerTag clones get their tag index/count nibble; other
          // payloads and single clones keep the source payload verbatim.
          if (sourceTag.tagSource == TAG_SRC_TIGERTAG && cloneTagCount > 1) {
            ntagWriteBuf[TT_USER_BYTE_START + 39] =
                (uint8_t)(((ti + 1) << 4) | (cloneTagCount & 0x0F));
          }
          writeOk = rfidWriteNTAGPages(ntagWriteBuf, ntagWritePages);
          rfid.PICC_HaltA();
          rfid.PCD_StopCrypto1();
          if (writeOk) snprintf(cloneMsg, sizeof(cloneMsg), "TigerTag cloned!");
          else snprintf(cloneMsg, sizeof(cloneMsg), "NTAG write failed!\nTry another NTAG card.");
        } else {
          // MIFARE Classic clone
          int sectOk = rfidWriteDump(dumpBuf, true);
          DBGF("[CLONE] Write result: %d/%d sectors OK\n", sectOk, NUM_SECTORS);
          writeOk = (sectOk == NUM_SECTORS);
          bool partial = (sectOk > 0 && sectOk < NUM_SECTORS);
          if (writeOk)
            snprintf(cloneMsg, sizeof(cloneMsg), "Clone complete!");
          else if (partial)
            snprintf(cloneMsg, sizeof(cloneMsg), "Partial! %d/16 sec\nCard already keyed?", sectOk);
          else
            snprintf(cloneMsg, sizeof(cloneMsg), "Write failed!\nTry a magic/FUID\ncard.");
        }
        break;
      }
      delay(18);
    }

    if (!gotCard) {
      ledFlash(255, 0, 0, 2);
      if (ti == 0) showStatus("Clone Tag\nTimeout. No card.");
      else showStatus("Clone Tag\nTag 2 timeout.\nTag 1 was cloned.");
      appState = S_WIFI_INFO;
      return;
    }

    if (!writeOk) {
      ledFlash(255, 0, 0, 3);
      if (ti == 1) {
        char m[160];
        snprintf(m, sizeof(m), "Clone Tag\nTag 2 failed!\nTag 1 was cloned.\n%s", cloneMsg);
        showStatus(m);
      } else {
        showStatus((String("Clone Tag\n") + cloneMsg).c_str());
      }
      appState = S_WIFI_INFO;
      return;
    }

    ledFlash(0, 255, 0, 3);
    if (ti < cloneTagCount - 1) continue;

    char m[128];
    snprintf(m, sizeof(m), "Clone Tag\n%s", cloneMsg);
    showStatus(m);
    delay(1200);
    if (!offerLabelPrint()) return;  // nav already handled
    showStatus(m);
    appState = S_WIFI_INFO;
    return;
  }
}
