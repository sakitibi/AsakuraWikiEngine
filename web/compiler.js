window.AskrCompiler = {
    /**
     * 複数ファイルのソース配列をWasmへ送り、C++側で結合・コンパイルしてバイトコードを取得する
     * @param {string[]} sourceTexts - 各ファイルのソースコードの配列
     * @returns {Uint8Array} バイトコードのバイナリ
     */
    compileArrayToBytecode: function(sourceTexts) {
        if (typeof Module === 'undefined' || !Module.HEAPU8) {
            throw new Error("Wasm module is not loaded yet.");
        }
        if (!sourceTexts || sourceTexts.length === 0) {
            throw new Error("Source texts array is empty.");
        }

        const encoder = new TextEncoder();
        const stringPtrs = [];
        let stringPtrsArrayPtr = 0;

        try {
            for (const text of sourceTexts) {
                const bytes = encoder.encode(text || "");
                const ptr = Module._malloc(bytes.length + 1);
                Module.HEAPU8.set(bytes, ptr);
                Module.HEAPU8[ptr + bytes.length] = 0;
                stringPtrs.push(ptr);
            }

            const ptrSize = 4;
            stringPtrsArrayPtr = Module._malloc(stringPtrs.length * ptrSize);
            
            const heap32 = new Uint32Array(Module.HEAPU8.buffer);
            const baseIndex = stringPtrsArrayPtr / ptrSize;
            for (let i = 0; i < stringPtrs.length; i++) {
                heap32[baseIndex + i] = stringPtrs[i];
            }

            const bufferPtr = Module._askr_compile(stringPtrsArrayPtr, stringPtrs.length);
            if (!bufferPtr) {
                throw new Error("Failed to compile: buffer pointer is null.");
            }

            const dataView = new DataView(Module.HEAPU8.buffer);
            const bytecodeSize = dataView.getUint32(bufferPtr, true);
            const bytecode = new Uint8Array(Module.HEAPU8.buffer, bufferPtr + 4, bytecodeSize).slice();

            if (bytecodeSize === 0){
                getWasmLastError();
            }

            Module._askr_free_buffer(bufferPtr);
            return bytecode;

        } finally {
            for (const ptr of stringPtrs) {
                Module._free(ptr);
            }
            if (stringPtrsArrayPtr) {
                Module._free(stringPtrsArrayPtr);
            }
        }
    },

    /**
     * バイトコード（Uint8Array）をWasmへ送り、デコンパイルされたソース文字列を取得する
     * @param {Uint8Array} bytecode - .askbのバイナリ配列
     * @returns {string} 復元されたPukiWikiソースコード
     */
    decompileFromBytecode: function(bytecode) {
        if (typeof Module === 'undefined' || !Module.HEAPU8) {
            throw new Error("Wasm module is not loaded yet.");
        }
        if (!bytecode || bytecode.byteLength === 0) {
            throw new Error("Bytecode is empty.");
        }

        const dataPtr = Module._malloc(bytecode.byteLength);
        Module.HEAPU8.set(bytecode, dataPtr);

        try {
            const strPtr = Module._askr_decompile(dataPtr, bytecode.byteLength);
            if (!strPtr) {
                throw new Error("Failed to decompile: returned pointer is null.");
            }

            const heap = Module.HEAPU8;
            let endPtr = strPtr;
            while (heap[endPtr] !== 0) {
                endPtr++;
            }
            const utf8Bytes = heap.subarray(strPtr, endPtr);
            const decoder = new TextDecoder("utf-8");
            const sourceText = decoder.decode(utf8Bytes).trim();

            Module._askr_free_string(strPtr);
            return sourceText;

        } finally {
            Module._free(dataPtr);
        }
    }
};

function getWasmLastError() {
    if (typeof Module._askr_get_last_error !== "function") {
        return "";
    }
    const errPtr = Module._askr_get_last_error();
    if (!errPtr) return "";
    try {
        const heap = Module.HEAPU8;
        let endPtr = errPtr;
        while (heap[endPtr] !== 0) endPtr++;
        return new TextDecoder("utf-8").decode(heap.subarray(errPtr, endPtr));
    } finally {
        if (typeof Module._askr_free_last_error === "function") {
            Module._askr_free_last_error(errPtr);
        }
    }
}

document.addEventListener("DOMContentLoaded", function() {
    // UI要素
    const pageTitle = document.getElementById('page-title');
    const modeCompileBtn = document.getElementById('mode-compile-btn');
    const modeDecompileBtn = document.getElementById('mode-decompile-btn');
    const inputLabel = document.getElementById('input-label');
    const outputLabel = document.getElementById('output-label');
    const dropText = document.getElementById('drop-text');
    const fileInput = document.getElementById('file-input');
    const dropArea = document.getElementById('drop-area');
    const fileNameDisplay = document.getElementById('file-name');
    const actionBtn = document.getElementById('action-btn');
    const statusDiv = document.getElementById('status');
    const outputInfo = document.getElementById('output-info');
    const downloadBtn = document.getElementById('download-btn');

    // 状態管理
    let currentMode = 'compile';
    let loadedSourceTexts = [];
    let loadedBytecode = null;
    let outputData = null; 
    let lastOutputFilename = "output.askb";

    // Wasmロード完了待機
    if (typeof Module !== 'undefined') {
        const origInit = Module.onRuntimeInitialized;
        Module.onRuntimeInitialized = () => {
            if (origInit) origInit();
            statusDiv.textContent = "Wasmモジュールの準備完了";
        };
    }

    // --- モード切り替え処理 ---
    function switchMode(mode) {
        if (currentMode === mode) return;
        currentMode = mode;

        loadedSourceTexts = [];
        loadedBytecode = null;
        outputData = null;
        fileInput.value = "";
        fileNameDisplay.textContent = "ファイルが選択されていません";
        actionBtn.disabled = true;
        downloadBtn.disabled = true;
        outputInfo.textContent = "まだ処理されていません";
        statusDiv.textContent = "準備完了";

        if (mode === 'compile') {
            modeCompileBtn.classList.add('active');
            modeDecompileBtn.classList.remove('active');
            pageTitle.textContent = "Askr Compiler";
            inputLabel.textContent = "Askr Source (.askr)";
            outputLabel.textContent = "Bytecode Output (.askb)";
            dropText.innerHTML = 'ファイルをドラッグ＆ドロップ<br><small>またはクリックしてファイルを選択 (.askr)</small>';
            fileInput.accept = ".askr";
            fileInput.multiple = true;
            actionBtn.textContent = "Compile to Bytecode";
            downloadBtn.textContent = "バイトコードをダウンロード (.askb)";
            lastOutputFilename = "output.askb";
        } else {
            modeDecompileBtn.classList.add('active');
            modeCompileBtn.classList.remove('active');
            pageTitle.textContent = "Askr Decompiler";
            inputLabel.textContent = "Askr Bytecode (.askb)";
            outputLabel.textContent = "Decompiled Source (.askr)";
            dropText.innerHTML = 'ファイルをドラッグ＆ドロップ<br><small>またはクリックしてファイルを選択 (.askb)</small>';
            fileInput.accept = ".askb";
            fileInput.multiple = false;
            actionBtn.textContent = "Decompile to Source";
            downloadBtn.textContent = "ソースコードをダウンロード (.askr)";
            lastOutputFilename = "output.askr";
        }
    }

    modeCompileBtn.addEventListener('click', () => switchMode('compile'));
    modeDecompileBtn.addEventListener('click', () => switchMode('decompile'));

    // --- ファイル読み込み処理 ---
    dropArea.addEventListener('click', () => fileInput.click());

    fileInput.addEventListener('change', (e) => {
        if (e.target.files.length > 0) {
            handleFiles(e.target.files);
        }
    });

    dropArea.addEventListener('dragover', (e) => {
        e.preventDefault();
        dropArea.style.background = '#f0f7ff';
    });

    dropArea.addEventListener('dragleave', () => {
        dropArea.style.background = '#fff';
    });

    dropArea.addEventListener('drop', (e) => {
        e.preventDefault();
        dropArea.style.background = '#fff';
        if (e.dataTransfer.files.length > 0) {
            handleFiles(e.dataTransfer.files);
        }
    });

    async function handleFiles(files) {
        const fileArray = Array.from(files);

        if (currentMode === 'compile') {
            lastOutputFilename = fileArray[0].name.replace(/\.[^/.]+$/, "") + ".askb";
            fileNameDisplay.textContent = `選択中: ${fileArray.map(f => f.name).join(', ')} (${fileArray.length}ファイル)`;

            try {
                const readPromises = fileArray.map(file => {
                    return new Promise((resolve, reject) => {
                        const reader = new FileReader();
                        reader.onload = (e) => resolve(e.target.result);
                        reader.onerror = (err) => reject(err);
                        reader.readAsText(file);
                    });
                });

                loadedSourceTexts = await Promise.all(readPromises);
                statusDiv.textContent = `${fileArray.length}個のファイルを読み込みました`;
                actionBtn.disabled = false;
            } catch (err) {
                console.error(err);
                statusDiv.textContent = "ファイルの読み込みに失敗しました";
            }
        } else {
            const file = fileArray[0];
            lastOutputFilename = file.name.replace(/\.[^/.]+$/, "") + ".askr";
            fileNameDisplay.textContent = `選択中: ${file.name} (${file.size} bytes)`;

            try {
                const arrayBuffer = await file.arrayBuffer();
                loadedBytecode = new Uint8Array(arrayBuffer);
                statusDiv.textContent = `バイトコードを読み込みました: ${file.name}`;
                actionBtn.disabled = false;
            } catch (err) {
                console.error(err);
                statusDiv.textContent = "ファイルの読み込みに失敗しました";
            }
        }
    }

    // --- 実行処理 (Compile / Decompile) ---
    actionBtn.addEventListener('click', () => {
        try {
            const startTime = performance.now();

            if (currentMode === 'compile') {
                if (loadedSourceTexts.length === 0) return;
                outputData = AskrCompiler.compileArrayToBytecode(loadedSourceTexts);
                const endTime = performance.now();

                statusDiv.textContent = `コンパイル成功: ${(endTime - startTime).toFixed(2)} ms`;
                outputInfo.innerHTML = `<strong>コンパイル成功！</strong><br>サイズ: ${outputData.byteLength} bytes`;
            } else {
                if (!loadedBytecode) return;
                outputData = AskrCompiler.decompileFromBytecode(loadedBytecode);
                const endTime = performance.now();

                const byteLen = new TextEncoder().encode(outputData).byteLength;
                statusDiv.textContent = `デコンパイル成功: ${(endTime - startTime).toFixed(2)} ms`;
                outputInfo.innerHTML = `<strong>デコンパイル成功！</strong><br>復元サイズ: ${byteLen} bytes (${outputData.split('\n').length} 行)`;
            }

            downloadBtn.disabled = false;

        } catch (err) {
            console.error(err);
            statusDiv.textContent = "エラーが発生しました";
            outputInfo.textContent = "Error: " + err.message;
            outputData = null;
            downloadBtn.disabled = true;
        }
    });

    // --- 指定されたダウンロード処理形式を維持 ---
    downloadBtn.addEventListener('click', () => {
        if (!outputData) return;

        try {
            const blob = new Blob([outputData], {type:"application/octet-stream"});
            const url = URL.createObjectURL(blob);
            const a = document.createElement("a");
            a.href = url;
            a.download = lastOutputFilename;
            a.click();
            URL.revokeObjectURL(url);
            
            statusDiv.textContent = `ファイルを保存しました: ${lastOutputFilename}`;
        } catch (err) {
            console.error(err);
            statusDiv.textContent = "ファイルの保存に失敗しました: " + err.message;
        }
    });
});