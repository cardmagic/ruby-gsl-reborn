require 'test_helper'
require 'tempfile'

class CountedInt
  def initialize(value)
    @value = value
    @calls = 0
  end

  attr_reader :calls

  def to_int
    @calls += 1
    @value
  end
end

class SpMatrixTest < GSL::TestCase
  SAMPLE = [
    [0.0, 1.5, 0.0, 0.0],
    [0.0, 0.0, 0.0, 4.25],
    [-2.0, 0.0, 0.0, 0.0]
  ].freeze

  def self.gsl_at_least?(major, minor)
    maj, min, = GSL::GSL_VERSION.split('.').map(&:to_i)
    maj > major || (maj == major && min >= minor)
  end

  def setup
    major, minor, = GSL::GSL_VERSION.split('.').map(&:to_i)
    unless major > 2 || (major == 2 && minor >= 1)
      omit 'GSL::SpMatrix requires GSL 2.1 or later'
    end
    assert defined?(GSL::SpMatrix), 'GSL 2.1+ should define GSL::SpMatrix'
  end

  def test_storage_constants
    assert_equal 0, GSL::SpMatrix::COO
    assert_equal 0, GSL::SpMatrix::TRIPLET
    assert_equal 1, GSL::SpMatrix::CSC
    assert_equal 1, GSL::SpMatrix::CCS
    assert_equal GSL::SpMatrix::COO, GSL::SpMatrix::TRIPLET
    assert_equal GSL::SpMatrix::CSC, GSL::SpMatrix::CCS
    if self.class.gsl_at_least?(2, 2)
      assert_equal 2, GSL::SpMatrix::CSR
      assert_equal 2, GSL::SpMatrix::CRS
      assert_equal GSL::SpMatrix::CSR, GSL::SpMatrix::CRS
    end
  end

  def test_alloc_shape_and_conversion_count
    rows = CountedInt.new(3)
    cols = CountedInt.new(4)
    matrix = GSL::SpMatrix.alloc(rows, cols)
    assert_equal 1, rows.calls
    assert_equal 1, cols.calls
    assert_equal [3, 4], matrix.size
    assert_equal 3, matrix.size1
    assert_equal 4, matrix.size2
    assert_equal 0, matrix.nnz
    assert_equal GSL::SpMatrix::COO, matrix.type

    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(0, 2) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(2, 0) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(-1, 2) }
    assert_raise(TypeError) { GSL::SpMatrix.alloc(nil, 2) }
    assert_raise(TypeError) { GSL::SpMatrix.alloc('3', 2) }
  end

  def test_alloc_nzmax_checks_storage_once
    storage = CountedInt.new(GSL::SpMatrix::CSC)
    matrix = GSL::SpMatrix.alloc_nzmax(2, 3, 4, storage)
    assert_equal 1, storage.calls
    assert_equal GSL::SpMatrix::CSC, matrix.type
    assert_equal [2, 3], matrix.size

    empty = GSL::SpMatrix.alloc_nzmax(2, 2, 0, GSL::SpMatrix::COO)
    empty.set(1, 0, 8.0)
    assert_abs empty.get(1, 0), 8.0, 1e-15, 'allocation with nzmax 0 still stores an element'

    assert_raise(ArgumentError) { GSL::SpMatrix.alloc_nzmax(2, 2, 1, 99) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc_nzmax(2, 2, -1, GSL::SpMatrix::COO) }
    assert_raise(TypeError) { GSL::SpMatrix.alloc_nzmax(2, 2, nil, GSL::SpMatrix::COO) }
  end

  def test_get_set_indices_and_duplicates
    matrix = build_sample
    assert_snapshot matrix, SAMPLE
    assert_equal 3, matrix.nnz

    row = CountedInt.new(0)
    col = CountedInt.new(1)
    assert_abs matrix.get(row, col), 1.5, 1e-15, 'one to_int conversion per index'
    assert_equal 1, row.calls
    assert_equal 1, col.calls

    assert_abs matrix.get(-1, 0), -2.0, 1e-15, 'negative row wraps'
    assert_abs matrix.get(0, -3), 1.5, 1e-15, 'negative column wraps'
    assert_raise(RangeError) { matrix.get(3, 0) }
    assert_raise(RangeError) { matrix.get(0, 4) }
    assert_raise(RangeError) { matrix.get(-4, 0) }
    assert_raise(TypeError) { matrix.get(nil, 0) }
    assert_raise(TypeError) { matrix.set(0, '1', 1.0) }

    assert_same matrix, matrix.set(0, 1, 9.0)
    assert_equal 3, matrix.nnz
    assert_abs matrix.get(0, 1), 9.0, 1e-15, 'duplicate coordinate replaces the value'

    matrix.set(2, 2, 0.0)
    assert_equal 4, matrix.nnz
    assert_abs matrix.get(2, 2), 0.0, 1e-15, 'explicit zero is stored'
    assert_abs matrix.ptr(2, 2), 0.0, 1e-15, 'ptr reads an explicit zero' if self.class.gsl_at_least?(2, 2)
    assert_abs matrix.get(2, 3), 0.0, 1e-15, 'missing element reads as zero'
  end

  def test_ptr_distinguishes_missing_elements
    omit 'ptr requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    matrix = build_sample
    assert_abs matrix.ptr(1, 3), 4.25, 1e-15, 'stored element'
    assert_nil matrix.ptr(1, 0)
    index = CountedInt.new(3)
    assert_abs matrix.ptr(1, index), 4.25, 1e-15, 'ptr converts an index once'
    assert_equal 1, index.calls
    assert_raise(RangeError) { matrix.ptr(0, 4) }
  end

  def test_set_zero_and_minmax
    matrix = build_sample
    min, max = matrix.minmax
    assert_abs min, -2.0, 1e-15, 'minimum'
    assert_abs max, 4.25, 1e-15, 'maximum'

    assert_same matrix, matrix.set_zero
    assert_equal 0, matrix.nnz
    assert_abs matrix.get(0, 1), 0.0, 1e-15, 'cleared element'
    assert_nil matrix.ptr(0, 1) if self.class.gsl_at_least?(2, 2)
    assert_raise(ArgumentError) { matrix.minmax }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(2, 2).minmax }
  end

  def test_set_rejects_compressed_storage
    omit 'compressed storage requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    compressed = build_sample.ccs
    before = snapshot(compressed)
    assert_raise(ArgumentError) { compressed.set(0, 0, 7.0) }
    assert_snapshot compressed, before
  end

  def test_equal_and_memcpy
    left = build_sample
    right = GSL::SpMatrix.alloc(3, 4)
    right.set(1, 3, 4.25)
    right.set(0, 1, 1.5)
    right.set(2, 0, -2.0)
    assert left.equal(right)
    assert left.equal(left)

    right.set(0, 1, 1.0)
    refute right.equal(left)

    copy = GSL::SpMatrix.alloc(3, 4)
    copy.set(0, 0, 9.0)
    assert_same copy, copy.memcpy(left)
    assert copy.equal(left)
    assert_raise(ArgumentError) { left.memcpy(left) }

    other_shape = GSL::SpMatrix.alloc(2, 2)
    assert_raise(ArgumentError) { other_shape.memcpy(left) }
    assert_raise(TypeError) { left.memcpy(GSL::Matrix.alloc(3, 4)) }
    if self.class.gsl_at_least?(2, 2)
      assert_raise(ArgumentError) { left.equal(left.ccs) }
      assert_raise(ArgumentError) { GSL::SpMatrix.alloc_nzmax(3, 4, 4, GSL::SpMatrix::CSC).memcpy(left) }
    end
  end

  def test_scale_and_dense_conversion
    matrix = build_sample
    assert_same matrix, matrix.scale(-2.0)
    assert_abs matrix.get(0, 1), -3.0, 1e-12, 'scaled stored element'
    assert_abs matrix.get(2, 0), 4.0, 1e-12, 'scaled negative element'
    assert_equal 3, matrix.nnz

    dense = GSL::Matrix.alloc(3, 4)
    dense[0, 0] = 1.0
    dense[1, 1] = 0.0
    dense[2, 3] = -4.0
    sparse = GSL::SpMatrix.alloc(3, 4)
    sparse.set(0, 0, 9.0)
    assert_same sparse, sparse.d2sp(dense)
    assert_equal 2, sparse.nnz
    assert_abs sparse.get(0, 0), 1.0, 1e-15, 'dense value copied'
    assert_abs sparse.get(2, 3), -4.0, 1e-15, 'negative dense value copied'
    assert_abs sparse.get(1, 1), 0.0, 1e-15, 'dense zero is omitted'

    out = GSL::Matrix.alloc(3, 4)
    out[0, 0] = 9.0
    assert_same out, sparse.sp2d(out)
    assert_abs out[0, 0], 1.0, 1e-15, 'sp2d replaces the previous dense value'
    assert_abs out[1, 1], 0.0, 1e-15, 'sp2d writes structural zeros'
    assert_abs out[2, 3], -4.0, 1e-15, 'sp2d writes the stored value'

    converted = sparse.to_m
    assert_instance_of GSL::Matrix, converted
    assert_abs converted[0, 0], 1.0, 1e-15, 'to_m'
    assert_abs converted[2, 3], -4.0, 1e-15, 'to_m stored value'
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(2, 2).d2sp(dense) }
    assert_raise(TypeError) { sparse.d2sp(sparse) }
  end

  def test_transpose_memcpy
    source = build_sample
    dest = GSL::SpMatrix.alloc(4, 3)
    dest.set(0, 0, 5.0)
    assert_same dest, dest.transpose_memcpy(source)
    assert_equal GSL::SpMatrix::COO, dest.type
    assert_equal [4, 3], dest.size
    assert_abs dest.get(1, 0), 1.5, 1e-12, 'transposed coordinate'
    assert_abs dest.get(0, 2), -2.0, 1e-12, 'transposed negative coordinate'
    assert_abs dest.get(3, 1), 4.25, 1e-12, 'transposed last coordinate'
    assert_equal 3, dest.nnz
    assert_raise(ArgumentError) { dest.transpose_memcpy(dest) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(3, 4).transpose_memcpy(source) }
  end

  def test_ccs_crs_transpose_and_tree
    omit 'CCS/CRS conversion requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    source = build_sample
    column = source.ccs
    row = source.crs
    assert_instance_of GSL::SpMatrix, column
    assert_instance_of GSL::SpMatrix, row
    assert_equal GSL::SpMatrix::CSC, column.type
    assert_equal GSL::SpMatrix::CSR, row.type
    assert_snapshot column, SAMPLE
    assert_snapshot row, SAMPLE
    assert_equal 3, column.nnz
    assert column.equal(source.ccs)

    assert_same source, source.transpose
    assert_equal GSL::SpMatrix::COO, source.type
    assert_equal [4, 3], source.size
    assert_abs source.get(1, 0), 1.5, 1e-12, 'in-place transpose'
    assert_same source, source.tree_rebuild
    assert_abs source.get(3, 1), 4.25, 1e-12, 'lookup after rebuilding the tree'

    flipped = column.transpose2
    assert_same column, flipped
    assert_equal GSL::SpMatrix::CSR, column.type
    assert_equal [4, 3], column.size
    assert_abs column.get(1, 0), 1.5, 1e-12, 'compressed transpose'
    assert_raise(ArgumentError) { column.tree_rebuild }
    assert_raise(ArgumentError) { column.ccs }
  end

  def test_text_and_binary_io
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    source = build_sample
    with_temp('.mtx') do |path|
      assert_same source, source.fprintf(path, '%.17g')
      text = File.read(path)
      assert_match(/MatrixMarket matrix coordinate real general/, text)
      assert_match(/^3\s+4\s+3$/, text)

      loaded = GSL::SpMatrix.fscanf(path)
      assert_equal GSL::SpMatrix::COO, loaded.type
      assert loaded.equal(source)

      File.open(path, 'w') { |file| source.fprintf(file, '%.17g') }
      File.open(path, 'r') { |file| assert GSL::SpMatrix.fscanf(file).equal(source) }

      assert_raise(ArgumentError) { source.fprintf(path, '%s') }
      assert_raise(ArgumentError) { source.fprintf(path, '%g %g') }
      assert_raise(ArgumentError) { source.fprintf(path, 'plain') }
      assert_raise(TypeError) { source.fprintf(path, nil) }
      assert_raise(IOError) { source.fprintf('/no/such/directory/spmatrix.txt', '%g') }
    end

    with_temp('.txt') do |bad|
      File.write(bad, "this is not a matrix\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(bad) }
    end

    with_temp('.bin') do |path|
      source.fwrite(path)
      restored = GSL::SpMatrix.alloc_nzmax(3, 4, 8, GSL::SpMatrix::COO)
      assert_same restored, restored.fread(path)
      assert restored.equal(source)

      column = source.ccs
      column.fwrite(path)
      column_restored = GSL::SpMatrix.alloc_nzmax(3, 4, 8, GSL::SpMatrix::CSC)
      File.open(path, 'rb') { |file| column_restored.fread(file) }
      assert column_restored.equal(column)

      too_small = GSL::SpMatrix.alloc_nzmax(3, 4, 1, GSL::SpMatrix::COO)
      source.fwrite(path)
      assert_raise(GSL::ERROR::EBADLEN) { too_small.fread(path) }
      assert_raise(GSL::ERROR::EBADLEN) { GSL::SpMatrix.alloc(2, 2).fread(path) }
    end
  end

  def test_fscanf_rejects_invalid_text_headers
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      File.write(path, "1 1 -4\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "-1 1 0\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "1 -1 0\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "2 2 999999999999\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "rows cols nnz\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "1 1 999999999999999999999999999999\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "% comment only\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }
    end
  end

  def test_fscanf_rejects_headers_that_request_huge_allocations
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      # gsl_spmatrix_alloc_nzmax sizes its work buffer by the larger
      # dimension and its entry arrays by nz, so a tiny header can ask
      # for gigabytes before any entry line is read.
      [
        "888888885 3 33\n",
        "777777777\v777773 0 00\n",
        "4294967295 1 1\n",
        "4294967295 4294967295 0\n",
        "100000000 1 0\n",
        "1000000 1000000 9000000\n"
      ].each do |header|
        File.write(path, header)
        assert_raise(ArgumentError, "expected ArgumentError for #{header.inspect}") do
          GSL::SpMatrix.fscanf(path)
        end
      end
    end
  end

  def test_fscanf_skips_blank_lines_before_header
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      File.write(path, "\n\n2 2 1\n1 2 3.5\n")
      loaded = GSL::SpMatrix.fscanf(path)
      assert_equal [2, 2], loaded.size
      assert_equal 1, loaded.nnz
      assert_abs loaded.get(0, 1), 3.5, 1e-12, 'blank lines before the header still load'
    end
  end

  def test_fscanf_reads_header_after_long_percent_comment
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      File.write(path, "%#{'x' * 1100}\n2 2 1\n1 2 3.5\n")
      loaded = GSL::SpMatrix.fscanf(path)
      assert_equal [2, 2], loaded.size
      assert_equal 1, loaded.nnz
      assert_abs loaded.get(0, 1), 3.5, 1e-12, 'comment longer than 1023 bytes still loads'
    end
  end

  def test_fscanf_rejects_header_text_in_long_line_continuations
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      # GSL fgets reads 1023 bytes, so the continuation "1 1 -4" is the
      # chunk GSL would treat as the header.
      File.write(path, "%#{'x' * 1022}1 1 -4\n2 2 1\n1 2 3.5\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }

      File.write(path, "#{'y' * 1023}1 1 -4\n2 2 1\n1 2 3.5\n")
      assert_raise(ArgumentError) { GSL::SpMatrix.fscanf(path) }
    end
  end

  def test_fscanf_reads_header_after_long_comment_with_non_numeric_continuation
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      File.write(path, "%#{'x' * 1022}not a header\n2 2 1\n1 2 3.5\n")
      loaded = GSL::SpMatrix.fscanf(path)
      assert_equal [2, 2], loaded.size
      assert_equal 1, loaded.nnz
      assert_abs loaded.get(0, 1), 3.5, 1e-12, 'non-numeric continuation still reaches the header'
    end
  end

  def test_fscanf_reads_header_after_percent_comments
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    with_temp('.txt') do |path|
      File.write(path, "% MatrixMarket matrix coordinate real general\n% comment\n2 2 1\n1 2 3.5\n")
      loaded = GSL::SpMatrix.fscanf(path)
      assert_equal [2, 2], loaded.size
      assert_equal 1, loaded.nnz
      assert_abs loaded.get(0, 1), 3.5, 1e-12, 'commented header still loads'
    end
  end

  def test_fscanf_round_trips_fprintf
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    source = build_sample
    with_temp('.mtx') do |path|
      source.fprintf(path, '%.17g')
      loaded = GSL::SpMatrix.fscanf(path)
      assert loaded.equal(source)
    end

    reader, writer = IO.pipe
    begin
      writer.write("% comment\n2 2 1\n1 2 3.5\n")
      writer.close
      loaded = GSL::SpMatrix.fscanf(reader)
      assert_equal [2, 2], loaded.size
      assert_abs loaded.get(0, 1), 3.5, 1e-12, 'pipe stream still loads'
    ensure
      reader.close unless reader.closed?
      writer.close unless writer.closed?
    end
  end

  def test_write_reports_a_full_device
    omit 'sparse I/O requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)
    omit 'this system has no writable /dev/full' unless File.writable?('/dev/full')

    matrix = build_sample
    assert_raise(Errno::ENOSPC) { matrix.fprintf('/dev/full', '%g') }
    assert_raise(Errno::ENOSPC) { matrix.fwrite('/dev/full') }
    File.open('/dev/full', 'w') do |file|
      assert_raise(Errno::ENOSPC) { matrix.fprintf(file, '%g') }
      assert_raise(Errno::ENOSPC) { matrix.fwrite(file) }
    end
  end

  def test_compress_csc_and_csr
    omit 'compress requires GSL 2.6' unless self.class.gsl_at_least?(2, 6)

    source = build_sample
    compressed = source.compress(GSL::SpMatrix::CSC)
    by_rows = source.compress(GSL::SpMatrix::CSR)
    assert_equal GSL::SpMatrix::CSC, compressed.type
    assert_equal GSL::SpMatrix::CSR, by_rows.type
    assert compressed.equal(source.ccs)
    assert by_rows.equal(source.crs)

    dest = GSL::SpMatrix.alloc_nzmax(3, 4, 1, GSL::SpMatrix::CSC)
    assert_same dest, dest.csc(source)
    assert dest.equal(compressed)
    row_dest = GSL::SpMatrix.alloc_nzmax(3, 4, 1, GSL::SpMatrix::CSR)
    assert_same row_dest, row_dest.csr(source)
    assert row_dest.equal(by_rows)

    assert_raise(ArgumentError) { dest.csc(compressed) }
    assert_raise(ArgumentError) { source.compress(GSL::SpMatrix::COO) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(2, 2).csc(source) }
    assert_equal 'COO', source.type_name
    assert_equal 'CSC', compressed.type_name
    assert_equal 'CSR', by_rows.type_name
  end

  def test_min_index
    omit 'min_index requires GSL 2.6' unless self.class.gsl_at_least?(2, 6)

    stable = GSL::SpMatrix.alloc(3, 3)
    stable.set(0, 0, 4.0)
    stable.set(2, 1, -5.0)
    assert_equal [2, 1], stable.min_index
    assert_equal [2, 1], stable.ccs.min_index
    assert_equal [2, 1], stable.crs.min_index

    # The minimum is the first stored CSC element and is not at (0, 0).
    # GSL 2.9 records that position. Earlier releases left it at (0, 0).
    first = build_min_matrix(-5.0, 4.0)
    column_expected = self.class.gsl_at_least?(2, 9) ? [2, 1] : [0, 0]
    assert_equal column_expected, first.ccs.min_index
    assert_equal [2, 1], first.crs.min_index
    assert_equal [2, 1], first.min_index
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc(2, 2).min_index }
  end

  def test_scale_rows_and_columns
    omit 'row and column scaling requires GSL 2.6' unless self.class.gsl_at_least?(2, 6)

    rows = GSL::Vector.alloc([2.0, 3.0, -1.0])
    scaled_rows = build_sample
    assert_same scaled_rows, scaled_rows.scale_rows(rows)
    assert_abs scaled_rows.get(0, 1), 3.0, 1e-12, 'row 0 scaled'
    assert_abs scaled_rows.get(1, 3), 12.75, 1e-12, 'row 1 scaled'
    assert_abs scaled_rows.get(2, 0), 2.0, 1e-12, 'row 2 scaled'

    columns = GSL::Vector.alloc([10.0, 0.5, 1.0, -2.0])
    scaled_columns = build_sample.ccs
    scaled_columns.scale_columns(columns)
    assert_abs scaled_columns.get(2, 0), -20.0, 1e-12, 'column 0 scaled'
    assert_abs scaled_columns.get(0, 1), 0.75, 1e-12, 'column 1 scaled'
    assert_abs scaled_columns.get(1, 3), -8.5, 1e-12, 'column 3 scaled'

    assert_raise(ArgumentError) { build_sample.scale_rows(GSL::Vector.alloc([1.0])) }
    assert_raise(ArgumentError) { build_sample.scale_columns(GSL::Vector.alloc([1.0, 2.0])) }
    assert_raise(TypeError) { build_sample.scale_rows([1.0, 2.0, 3.0]) }
  end

  def test_add_and_aliasing
    omit 'CCS conversion requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    left = triplet_sum_left.ccs
    right = triplet_sum_right.ccs
    sum = GSL::SpMatrix.alloc_nzmax(3, 3, 1, GSL::SpMatrix::CSC)
    assert_same sum, sum.add(left, right)
    assert_abs sum.get(0, 0), 5.0, 1e-12, 'overlapping sum'
    assert_abs sum.get(1, 0), 2.0, 1e-12, 'left-only sum'
    assert_abs sum.get(0, 1), 5.0, 1e-12, 'right-only sum'
    assert_abs sum.get(1, 2), 6.0, 1e-12, 'right-only corner'
    assert_abs sum.get(2, 2), 3.0, 1e-12, 'left-only corner'
    assert_abs sum.get(2, 1), 0.0, 1e-12, 'structural zero stays zero'

    doubled = GSL::SpMatrix.alloc_nzmax(3, 3, 1, GSL::SpMatrix::CSC)
    doubled.add(left, left)
    assert_abs doubled.get(0, 0), 2.0, 1e-12, 'matrix added to itself'
    assert_abs doubled.get(1, 0), 4.0, 1e-12, 'doubled column'
    assert_abs doubled.get(2, 2), 6.0, 1e-12, 'doubled corner'

    # GSL 2.9 returns EINVAL when the output aliases an input. Earlier
    # releases returned success and a wrong matrix. The binding rejects the
    # alias on every version and leaves both inputs unchanged.
    before_left = snapshot(left)
    before_right = snapshot(right)
    assert_raise(ArgumentError) { left.add(left, right) }
    assert_raise(ArgumentError) { right.add(left, right) }
    assert_snapshot left, before_left
    assert_snapshot right, before_right

    assert_raise(ArgumentError) { sum.add(triplet_sum_left, triplet_sum_right) }
    assert_raise(ArgumentError) { sum.add(left, triplet_sum_right.crs) }
    assert_raise(ArgumentError) { GSL::SpMatrix.alloc_nzmax(2, 2, 1, GSL::SpMatrix::CSC).add(left, right) }
    assert_raise(TypeError) { sum.add(left, GSL::Matrix.alloc(3, 3)) }
  end

  def test_dense_arithmetic_and_norm1
    omit 'dense sparse arithmetic requires GSL 2.6' unless self.class.gsl_at_least?(2, 6)

    original = dense_base
    added = dense_base
    sparse = build_sample
    assert_same added, sparse.add_to_dense(added)
    assert_dense_sample_added added

    if self.class.gsl_at_least?(2, 7)
      summed = dense_base
      assert_same summed, sparse.dense_add(summed)
      assert_dense_sample_added summed

      difference = dense_base
      sparse.dense_sub(difference)
      assert_abs difference[0, 1], 0.5, 1e-12, 'dense_sub column'
      assert_abs difference[1, 3], -4.25, 1e-12, 'dense_sub stored value'
      assert_abs difference[2, 0], 6.0, 1e-12, 'dense_sub negative sparse value'
      assert_abs difference[0, 0], original[0, 0], 1e-12, 'untouched dense entry'

      assert_abs sparse.ccs.norm1, 4.25, 1e-12, 'CSC 1-norm'
      assert_abs sparse.crs.norm1, 4.25, 1e-12, 'CSR 1-norm'
      assert_abs sparse.norm1, 4.25, 1e-12, 'COO 1-norm'
      assert_abs GSL::SpMatrix.alloc(3, 4).norm1, 0.0, 1e-15, 'empty 1-norm'
    end

    assert_raise(ArgumentError) { sparse.add_to_dense(GSL::Matrix.alloc(2, 2)) }
    assert_raise(TypeError) { sparse.add_to_dense(sparse) }
  end

  def test_garbage_collection_releases_matrices
    30.times do
      matrix = GSL::SpMatrix.alloc(4, 4)
      matrix.set(1, 2, 3.5)
      matrix.scale(2.0)
      converted = matrix.to_m
      assert_abs converted[1, 2], 7.0, 1e-12, 'value survives until the matrix is collected'
      matrix.ccs if self.class.gsl_at_least?(2, 2)
    end
    GC.start
  end

  private

  def build_sample
    matrix = GSL::SpMatrix.alloc(3, 4)
    matrix.set(0, 1, 1.5)
    matrix.set(2, 0, -2.0)
    matrix.set(1, 3, 4.25)
    matrix
  end

  def build_min_matrix(first, later)
    matrix = GSL::SpMatrix.alloc(3, 3)
    matrix.set(2, 1, first)
    matrix.set(0, 2, later)
    matrix
  end

  def triplet_sum_left
    matrix = GSL::SpMatrix.alloc(3, 3)
    matrix.set(0, 0, 1.0)
    matrix.set(1, 0, 2.0)
    matrix.set(2, 2, 3.0)
    matrix
  end

  def triplet_sum_right
    matrix = GSL::SpMatrix.alloc(3, 3)
    matrix.set(0, 0, 4.0)
    matrix.set(0, 1, 5.0)
    matrix.set(1, 2, 6.0)
    matrix
  end

  def dense_base
    dense = GSL::Matrix.alloc(3, 4)
    dense[0, 0] = 1.0
    dense[0, 1] = 2.0
    dense[1, 2] = 3.0
    dense[2, 0] = 4.0
    dense
  end

  def snapshot(matrix)
    Array.new(matrix.size1) do |row|
      Array.new(matrix.size2) { |column| matrix.get(row, column) }
    end
  end

  def assert_snapshot(matrix, rows)
    assert_equal rows.size, matrix.size1
    assert_equal rows.first.size, matrix.size2
    rows.each_with_index do |row, i|
      row.each_with_index do |value, j|
        assert_abs matrix.get(i, j), value, 1e-12, "element #{i},#{j}"
      end
    end
  end

  def assert_dense_sample_added(dense)
    assert_abs dense[0, 0], 1.0, 1e-12, 'untouched dense corner'
    assert_abs dense[0, 1], 3.5, 1e-12, 'dense plus sparse'
    assert_abs dense[1, 2], 3.0, 1e-12, 'untouched dense middle'
    assert_abs dense[1, 3], 4.25, 1e-12, 'sparse value added into a zero'
    assert_abs dense[2, 0], 2.0, 1e-12, 'negative sparse value added'
  end

  def with_temp(suffix)
    file = Tempfile.new(['gsl-spmatrix', suffix])
    file.close
    yield file.path
  ensure
    file.close! if file
  end
end
