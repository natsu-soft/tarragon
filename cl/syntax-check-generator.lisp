(defmacro add-parskips (stream x &optional form &rest rest)
  (cond
	((null form) x)
	((null rest) `(progn ,x (format ,stream "~%") ,form))
	(:else `(add-parskips (add-parskips ,x ,form) ,@rest))))

(defmacro file-and-stdout (filename stream &rest forms)
  `(progn
	 (with-open-file (stream ,filename
							 :direction :output
							 :if-exists :supersede
							 :if-does-not-exist :create)
	   (add-parskips stream ,@forms))
	 (format t "> wrote ~A:~%" ,filename)
	 (let ((stream *standard-output*))
	   (add-parskips stream ,@forms))))

(defmacro syntax-check (dest elem-name &rest syntax-rules)
  `(progn
       (format ,dest "static void syntax_check_~A(int32_t* idx_ptr, struct thread_context* ctx)~%" ,elem-name)
       (write-line "{" ,dest)
       (write-line "    const int32_t idx = *idx_ptr;" ,dest)
       (write-line "    struct metadata_header* header = ((struct metadata_header*)(idx_ptr - idx)) - 1;" ,dest)
       (write-line "    source_data_t* src_data = header->src_data;" ,dest)
	   (if (null ,syntax-rules) (write-line "    /* TODO: rules */" ,dest)
		   ;; TODO: ya ya ya
		   )
       (write-line "}" ,dest)))

(file-and-stdout "temp.c" 'stream
 (syntax-check stream "foo")
 (syntax-check stream "foo"))
